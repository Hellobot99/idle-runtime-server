#include "EconomySystem.h"

#include <iostream>

#include "LevelSystem.h"
#include "WorldEventSystem.h"

EconomySystem::EconomySystem(LevelSystem* levelSystem) : levelSystem_(levelSystem) {}

// 매 프레임 호출되는 메인 업데이트 루프
void EconomySystem::Update(float dt, UserManager& userMgr) {
    // 1. 시간 누적
    incomeTimer_ += dt;

    // 2. 주기(5초)가 되었는지 체크
    if (incomeTimer_ >= INCOME_INTERVAL) {
        ProcessPassiveIncome(userMgr);
        incomeTimer_ = 0.0f;  // 타이머 초기화
    }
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
            std::cout << "[Economy] User " << user->GetNickname() << " earned " << income << " credits." << std::endl;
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

    // 1. 메모리 업데이트 (User.h의 변수명도 credits_로 변경되었다고 가정)
    uint64_t current = user->GetCredits();
    user->SetCredits(current + amount);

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

    return true;
}

// 돈 쓰기 (메모리 + DB 저장)
bool EconomySystem::SpendMoney(std::shared_ptr<User> user, int64_t amount) {
    if (!user || amount <= 0) return false;

    // 1. 잔액 체크
    if (user->GetCredits() < static_cast<uint64_t>(amount)) {
        return false;  // 잔액 부족
    }

    // 2. 메모리 차감 (User 클래스의 SpendCredits 함수 사용 권장)
    if (user->SpendCredits(amount)) {
        // 3. DB 비동기 저장
        PersistenceManager::Instance().SaveUserCredits(user->GetPlayerId(), user->GetCredits());
        return true;
    }

    return false;
}