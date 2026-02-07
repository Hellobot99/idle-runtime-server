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

// 매 프레임 호출되는 메인 업데이트 루프
void EconomySystem::Update(float dt, UserManager& userMgr) {
    // [변경] CPS 온디맨드 계산 방식으로 전환
    // 기존 5초 주기 자동 지급 로직은 제거됨
    // 크레딧은 필요한 시점(사용/조회)에 User::GetCurrentCredits()로 실시간 계산
    (void)dt;       // unused
    (void)userMgr;  // unused
}

// [CPS 온디맨드] 현재까지 누적된 크레딧을 계산하여 적용
uint64_t EconomySystem::ApplyAccumulatedCredits(std::shared_ptr<User> user) {
    if (!user) return 0;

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

// 접속 중인 모든 유저에게 자원 지급
void EconomySystem::ProcessPassiveIncome(UserManager& userMgr) {
    auto& users = userMgr.GetUsers();

    for (auto& pair : users) {
        auto user = pair.second;
        if (!user) continue;

        // 1. 채굴량 계산
        int64_t income = CalculateIncomePerTick(user);

        // 2. 돈 지급 (수입이 있을 때만)
        if (income > 0) {
            EarnMoney(user, income);
        }
    }
}

// 유저별 틱당 수입 계산
int64_t EconomySystem::CalculateIncomePerTick(std::shared_ptr<User> user) {
    // === 스킬 보너스 계산 ===
    User::SkillBonus skillBonus = user->CalculateSkillBonus();

    // === 툴 보너스 계산 ===
    User::ToolBonus toolBonus = user->CalculateToolBonus();

    // === 하드웨어 시너지 계산 (스킬 + 툴 보너스 적용) ===
    // 1. CPU: 기본 수입 결정 (기본금 × 레벨 × 1.1, 툴 레벨 보너스 적용)
    int32_t cpuLevel = user->GetCpuLevel() + toolBonus.hwCpuLevelAdd;
    if (cpuLevel < 1) cpuLevel = 1;
    double baseCpuIncome = 10.0 * cpuLevel * 1.1;

    // Final_CPU = (Base_CPU + CPU_ADD) * (1.0 + CPU_MUL) * (1.0 + 툴 HW효율)
    double finalCpuIncome =
        (baseCpuIncome + skillBonus.cpuAdd) * (1.0 + skillBonus.cpuMul) * (1.0 + toolBonus.hwCpuEff);

    // 2. RAM: 해킹 라인 수 (툴 레벨 보너스 적용)
    int32_t ramLevel = user->GetRamLevel() + toolBonus.hwRamLevelAdd;
    if (ramLevel < 1) ramLevel = 1;
    double baseRamLines = 1.0 + (ramLevel / 2.0);

    // Final_RAM = (Base_RAM + RAM_ADD) * (1.0 + RAM_MUL) * (1.0 + 툴 HW효율)
    double finalRamLines = (baseRamLines + skillBonus.ramAdd) * (1.0 + skillBonus.ramMul) * (1.0 + toolBonus.hwRamEff);

    // 3. Network: 속도 가속 배율 (툴 레벨 보너스 적용)
    int32_t networkLevel = user->GetNetworkLevel() + toolBonus.hwNetLevelAdd;
    if (networkLevel < 1) networkLevel = 1;
    double baseNetworkMul = 1.0 + (networkLevel * 0.15);

    // Final_NET = (Base_NET + NET_ADD) * (1.0 + NET_MUL) * (1.0 + 툴 HW효율)
    double finalNetworkMul =
        (baseNetworkMul + skillBonus.netAdd) * (1.0 + skillBonus.netMul) * (1.0 + toolBonus.hwNetEff);

    // === 최종 수입 계산 ===
    double finalIncome = finalCpuIncome * finalRamLines * finalNetworkMul;

    // 크레딧 획득량 % 보너스 (INCOME_CREDIT_PER)
    finalIncome *= (1.0 + toolBonus.incomeCreditPer);

    // 월드 이벤트 배율 적용
    if (worldEventSystem_) {
        finalIncome *= worldEventSystem_->GetCreditMultiplier();
    }

    return static_cast<int64_t>(finalIncome);
}

// 돈 벌기 (메모리 + DB 저장 + 경험치 지급)
bool EconomySystem::EarnMoney(std::shared_ptr<User> user, int64_t amount) {
    if (!user || amount <= 0) return false;

    // [CPS 온디맨드] 누적 크레딧 먼저 적용
    ApplyAccumulatedCredits(user);

    // 1. 메모리 업데이트
    uint64_t current = user->GetCredits();
    user->SetCredits(current + amount);

    // 리더보드 업데이트
    if (leaderboardManager_) {
        leaderboardManager_->UpdateCredits(user->GetPlayerId(), user->GetNickname(),
                                           user->GetCredits());
    }

    // 2. DB 비동기 저장 (크레딧 + 경험치)
    PersistenceManager::Instance().SaveUserCredits(user->GetPlayerId(), user->GetCredits());
    PersistenceManager::Instance().SaveUserLevelExp(user->GetPlayerId(), user->GetLevel(), user->GetExp());

    // 3. 경험치 지급 (크레딧 / 100, 누적 방식)
    if (levelSystem_) {
        // 크레딧을 누적 경험치에 추가
        user->AddPendingExp(static_cast<double>(amount));

        // 100 이상이면 경험치로 변환
        double pending = user->GetPendingExp();
        if (pending >= 100.0) {
            int64_t expToGain = static_cast<int64_t>(pending / 100.0);
            double remainder = pending - (expToGain * 100.0);
            user->SetPendingExp(remainder);
            levelSystem_->GainExp(user, expToGain);
        }
    }

    Protocol::S_UpdateGoods pkt;
    pkt.set_current_credits(user->GetCredits());
    pkt.set_current_dia(user->GetDia());
    user->Send(Protocol::PacketId::S_UPDATE_GOODS, pkt);

    return true;
}

// 돈 쓰기 (메모리 + DB 저장)
bool EconomySystem::SpendMoney(std::shared_ptr<User> user, int64_t amount) {
    if (!user || amount <= 0) return false;

    // [CPS 온디맨드] 누적 크레딧 먼저 적용
    ApplyAccumulatedCredits(user);

    // 1. 잔액 체크
    if (user->GetCredits() < static_cast<uint64_t>(amount)) {
        return false;  // 잔액 부족
    }

    // 2. 메모리 차감 (User 클래스의 SpendCredits 함수 사용 권장)
    if (user->SpendCredits(amount)) {
        // 리더보드 업데이트
        if (leaderboardManager_) {
            leaderboardManager_->UpdateCredits(user->GetPlayerId(), user->GetNickname(),
                                               user->GetCredits());
        }

        // 3. DB 비동기 저장
        PersistenceManager::Instance().SaveUserCredits(user->GetPlayerId(), user->GetCredits());

        Protocol::S_UpdateGoods pkt;
        pkt.set_current_credits(user->GetCredits());
        pkt.set_current_dia(user->GetDia());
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

EconomySystem::ManualClickResult EconomySystem::ProcessManualClickBatch(
    std::shared_ptr<User> user, int32_t clickCount) {

    ManualClickResult result;

    if (!user) {
        result.message = "Invalid user";
        return result;
    }

    // 검증: 5초 동안 최대 50회 (초당 10회)
    const int32_t MAX_CLICKS_PER_5SEC = 50;

    if (clickCount <= 0) {
        result.message = "Invalid click count";
        return result;
    }

    if (clickCount > MAX_CLICKS_PER_5SEC) {
        result.message = "Too many clicks detected";
        std::cerr << "[Economy] SUSPICIOUS: User " << user->GetNickname()
                  << " sent " << clickCount << " clicks (max: "
                  << MAX_CLICKS_PER_5SEC << ")" << std::endl;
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
        EarnMoney(user, totalReward);
    }

    result.success = true;
    result.earnedCredits = totalReward;
    result.processedClicks = clickCount;
    result.message = "Clicks processed";

    return result;
}