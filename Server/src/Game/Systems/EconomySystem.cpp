#include "EconomySystem.h"

#include <chrono>
#include <iostream>

#include "LeaderboardManager.h"
#include "LevelSystem.h"
#include "WorldEventSystem.h"

EconomySystem::EconomySystem(LevelSystem* levelSystem) : levelSystem_(levelSystem) {}

// 현재 시각을 밀리초로 반환
static int64_t GetCurrentTimeMs() {
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

// 매 프레임 호출되는 메인 업데이트 루프 (틱 기반 CPS 지급)
void EconomySystem::Update(float dt, UserManager& userMgr) {
    incomeTimer_ += dt;
    if (incomeTimer_ < INCOME_INTERVAL) return;
    incomeTimer_ = 0.0f;

    for (auto& [id, user] : userMgr.GetUsers()) {
        if (!user || !user->IsGameEntered()) continue;
        if (!user->IsTutorialComplete()) continue;  // 튜토리얼 미완료

        double cps = user->CalculateCPS();
        if (worldEventSystem_) cps *= worldEventSystem_->GetCreditMultiplier();

        uint64_t earned = static_cast<uint64_t>(cps * INCOME_INTERVAL);
        if (earned == 0) continue;

        user->SetCredits(user->GetCredits() + earned);

        // EXP 지급 (크레딧 100당 1)
        int64_t expToGain = 0;
        int32_t levelDelta = 0;
        if (levelSystem_) {
            user->AddPendingExp(static_cast<double>(earned));
            double pending = user->GetPendingExp();
            if (pending >= 100.0) {
                expToGain = static_cast<int64_t>(pending / 100.0);
                user->SetPendingExp(pending - expToGain * 100.0);
                int32_t levelBefore = user->GetLevel();
                levelSystem_->GainExp(user, expToGain);
                levelDelta = user->GetLevel() - levelBefore;
            }
        }

        // DB 저장 (비동기)
        PersistenceManager::Instance().SaveUserCredits(user->GetPlayerId(), user->GetCredits());

        // 클라이언트 델타 패킷 (절댓값 아닌 이번 틱 증가분만 전송 → 롤백 방지)
        // 레벨업 시 ProcessLevelUp이 S_PLAYER_INFO(절댓값)를 보내므로 이중 적용 방지: exp/level=0
        Protocol::S_UpdateGoods pkt;
        pkt.set_current_credits(earned);
        pkt.set_current_exp(levelDelta == 0 ? static_cast<uint64_t>(expToGain) : 0);
        pkt.set_current_level(0);
        pkt.set_is_delta(true);
        user->Send(Protocol::PacketId::S_UPDATE_GOODS, pkt);
    }
}

// [CPS 온디맨드] 현재까지 누적된 크레딧을 계산하여 적용
uint64_t EconomySystem::ApplyAccumulatedCredits(std::shared_ptr<User> user) {
    if (!user) return 0;
    if (!user->IsTutorialComplete()) return 0;  // 튜토리얼 미완료 상태

    int64_t now = GetCurrentTimeMs();
    int64_t lastTime = user->GetLastCpsCalcTime();

    // 초기화 안됨 또는 시간 이상
    if (lastTime == 0 || now < lastTime) {
        user->SetLastCpsCalcTime(now);
        PersistenceManager::Instance().SaveUserCreditsAndTime(user->GetPlayerId(), user->GetCredits(), now);
        return 0;
    }

    double elapsedSec = (now - lastTime) / 1000.0;

    // 경과 시간이 너무 크면 (24시간 = 86400초)
    if (elapsedSec > 86400.0) {
        elapsedSec = 86400.0;
    }

    if (elapsedSec <= 0.0) {
        return 0;  // 시간이 안 지났으면 아무것도 안 함
    }

    // CPS 계산 (User 클래스의 CalculateCPS 활용)
    double cps = user->CalculateCPS();

    // 월드 이벤트 배율 적용
    if (worldEventSystem_) {
        cps *= worldEventSystem_->GetCreditMultiplier();
    }

    uint64_t earnedCredits = static_cast<uint64_t>(cps * elapsedSec);

    if (earnedCredits > 0) {
        // 크레딧 추가
        uint64_t newCredits = user->GetCredits() + earnedCredits;
        user->SetCredits(newCredits);

        // 시각 갱신
        user->SetLastCpsCalcTime(now);

        // DB 저장
        PersistenceManager::Instance().SaveUserCreditsAndTime(user->GetPlayerId(), newCredits, now);

        // 경험치 지급 (크레딧 100당 경험치 1)
        if (levelSystem_) {
            user->AddPendingExp(static_cast<double>(earnedCredits));
            double pending = user->GetPendingExp();
            if (pending >= 100.0) {
                int64_t expToGain = static_cast<int64_t>(pending / 100.0);
                double remainder = pending - (expToGain * 100.0);
                user->SetPendingExp(remainder);
                levelSystem_->GainExp(user, expToGain);
            }
        }
    }

    return earnedCredits;
}

// 돈 벌기 (메모리 + DB 저장 + 경험치 지급)
bool EconomySystem::EarnMoney(std::shared_ptr<User> user, int64_t amount, bool sendPacket) {
    if (!user || amount <= 0) return false;

    // 1. 메모리 업데이트
    uint64_t current = user->GetCredits();
    user->SetCredits(current + amount);

    // 리더보드 업데이트
    if (leaderboardManager_) {
        auto pid = user->GetPlayerId();
        auto nick = user->GetNickname();
        auto credits = user->GetCredits();
        auto lm = leaderboardManager_;
        PersistenceManager::Instance().PushAsyncTask(
            [lm, pid, nick, credits]() { lm->UpdateCredits(pid, nick, credits); });
    }

    // 2. DB 비동기 저장 (크레딧 + 경험치)
    PersistenceManager::Instance().SaveUserCredits(user->GetPlayerId(), user->GetCredits());
    PersistenceManager::Instance().SaveUserLevelExp(user->GetPlayerId(), user->GetLevel(), user->GetExp());

    // 3. 경험치 지급 (크레딧 / 100, 누적 방식)
    int64_t expDelta = 0;
    int32_t levelDelta = 0;
    if (levelSystem_) {
        user->AddPendingExp(static_cast<double>(amount));
        double pending = user->GetPendingExp();
        if (pending >= 100.0) {
            int64_t expToGain = static_cast<int64_t>(pending / 100.0);
            double remainder = pending - (expToGain * 100.0);
            user->SetPendingExp(remainder);
            int32_t levelBefore = user->GetLevel();
            levelSystem_->GainExp(user, expToGain);
            expDelta = expToGain;
            levelDelta = user->GetLevel() - levelBefore;
        }
    }

    if (sendPacket) {
        // 레벨업 시 ProcessLevelUp이 S_PLAYER_INFO(절댓값)를 보내므로 이중 적용 방지: exp/level=0
        Protocol::S_UpdateGoods pkt;
        pkt.set_current_credits(static_cast<uint64_t>(amount));
        pkt.set_current_exp(levelDelta == 0 ? static_cast<uint64_t>(expDelta) : 0);
        pkt.set_current_level(0);
        pkt.set_is_delta(true);
        user->Send(Protocol::PacketId::S_UPDATE_GOODS, pkt);
    }

    return true;
}

// 돈 쓰기 (메모리 + DB 저장)
bool EconomySystem::SpendMoney(std::shared_ptr<User> user, int64_t amount) {
    if (!user || amount <= 0) return false;

    User::SkillBonus skillBonus = user->CalculateSkillBonus();
    amount = static_cast<int64_t>(amount * (1.0 - skillBonus.shopDiscount));

    // 1. 잔액 체크
    if (user->GetCredits() < static_cast<uint64_t>(amount)) {
        return false;  // 잔액 부족
    }

    // 2. 메모리 차감 (User 클래스의 SpendCredits 함수 사용 권장)
    if (user->SpendCredits(amount)) {
        // 리더보드 업데이트
        if (leaderboardManager_) {
            auto pid = user->GetPlayerId();
            auto nick = user->GetNickname();
            auto credits = user->GetCredits();
            auto lm = leaderboardManager_;
            PersistenceManager::Instance().PushAsyncTask(
                [lm, pid, nick, credits]() { lm->UpdateCredits(pid, nick, credits); });
        }

        // 3. DB 비동기 저장
        PersistenceManager::Instance().SaveUserCredits(user->GetPlayerId(), user->GetCredits());

        Protocol::S_UpdateGoods pkt;
        pkt.set_current_credits(user->GetCredits());
        pkt.set_current_dia(user->GetDia());
        pkt.set_current_exp(user->GetExp());
        pkt.set_current_level(user->GetLevel());
        user->Send(Protocol::PacketId::S_UPDATE_GOODS, pkt);

        return true;
    }

    return false;
}

// ============================================================
// 오프라인 보상 처리
// ============================================================

EconomySystem::OfflineRewardResult EconomySystem::ProcessOfflineReward(std::shared_ptr<User> user) {
    OfflineRewardResult result;

    if (!user) {
        result.message = "Invalid user";
        return result;
    }

    if (!user->IsTutorialComplete()) {
        result.message = "Tutorial not cleared";
        return result;
    }

    int64_t lastLogout = user->GetLastLogoutTime();
    if (lastLogout <= 0) {
        // 최초 로그인 또는 로그아웃 기록 없음
        result.message = "No logout record";
        return result;
    }

    int64_t now = std::time(nullptr);
    int64_t offlineSeconds = now - lastLogout;

    // 최소 오프라인 시간 체크 (10초 미만은 무시)
    if (offlineSeconds < 10) {
        result.message = "Offline time too short";
        return result;
    }

    // 최대 12시간 (43200초) 제한
    const int64_t MAX_OFFLINE_SECONDS = 12 * 60 * 60;
    if (offlineSeconds > MAX_OFFLINE_SECONDS) {
        offlineSeconds = MAX_OFFLINE_SECONDS;
    }

    // CPS 계산
    double cps = user->CalculateCPS();

    // 월드 이벤트 배율 적용
    if (worldEventSystem_) {
        cps *= worldEventSystem_->GetCreditMultiplier();
    }

    // 오프라인 효율 계산 (기본 50%, 툴로 최대 100%까지 가능)
    double efficiency = 0.5;
    User::ToolBonus toolBonus = user->CalculateToolBonus();
    if (toolBonus.rewardOffline > 0.0) {
        efficiency += toolBonus.rewardOffline;
        if (efficiency > 1.0) efficiency = 1.0;  // 최대 100%
    }

    // 오프라인 크레딧 = CPS * 시간 * 효율
    uint64_t offlineCredits = static_cast<uint64_t>(cps * offlineSeconds * efficiency);

    if (offlineCredits > 0) {
        // CPS 온디맨드 타이머를 현재 시각으로 리셋 (중복 지급 방지)
        user->SetLastCpsCalcTime(GetCurrentTimeMs());
        EarnMoney(user, offlineCredits);
    }

    result.hasReward = true;
    result.offlineSeconds = offlineSeconds;
    result.earnedCredits = offlineCredits;
    result.cpsUsed = cps;
    result.efficiency = efficiency;
    result.message = "Offline reward processed";

    return result;
}

// ============================================================
// 수동 클릭 배치 처리
// ============================================================

EconomySystem::ManualClickResult EconomySystem::ProcessManualClickBatch(std::shared_ptr<User> user,
                                                                        int32_t clickCount) {
    ManualClickResult result;

    if (!user) {
        result.message = "Invalid user";
        return result;
    }

    // 검증: 5초 동안 최대 150회 (초당 30회)
    const int32_t MAX_CLICKS_PER_5SEC = 150;

    if (clickCount <= 0) {
        result.message = "Invalid click count";
        return result;
    }

    if (clickCount > MAX_CLICKS_PER_5SEC) {
        result.message = "Too many clicks detected";
        std::cerr << "[Economy] SUSPICIOUS: User " << user->GetNickname() << " sent " << clickCount
                  << " clicks (max: " << MAX_CLICKS_PER_5SEC << ")" << std::endl;
        return result;
    }

    // CPS 계산
    double cps = user->CalculateCPS();

    // 월드 이벤트 배율 적용
    if (worldEventSystem_) {
        cps *= worldEventSystem_->GetCreditMultiplier();
    }

    // 총 획득 크레딧 = CPS * 클릭 횟수
    uint64_t totalReward = static_cast<uint64_t>(cps * clickCount);

    if (totalReward > 0) {
        int64_t expBefore = user->GetExp();
        int32_t levelBefore = user->GetLevel();
        EarnMoney(user, totalReward, /*sendPacket=*/false);  // 패킷은 호출자가 직접 전송
        result.expDelta = user->GetExp() - expBefore;
        result.levelDelta = user->GetLevel() - levelBefore;
    }

    result.success = true;
    result.earnedCredits = totalReward;
    result.processedClicks = clickCount;
    result.message = "Clicks processed";

    return result;
}