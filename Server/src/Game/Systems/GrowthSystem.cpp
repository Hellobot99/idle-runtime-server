#include "GrowthSystem.h"

#include <iostream>

#include "Config/ConfigManager.h"
#include "EconomySystem.h"

uint64_t GrowthSystem::CalculateCost(int32_t type, int32_t currentLevel) {
    auto& config = ConfigManager::Instance();

    // 부품별 기본 가격 결정 (config에서 읽기)
    uint64_t baseCost = config.GetCPUBaseCost();  // 기본값
    switch (type) {
        case 1:
            baseCost = config.GetCPUBaseCost();
            break;
        case 2:
            baseCost = config.GetRAMBaseCost();
            break;
        case 3:
            baseCost = config.GetNetworkBaseCost();
            break;
    }

    // 공식: 부품별 기본 가격 * (multiplier ^ 현재레벨)
    double multiplier = std::pow(config.GetCostMultiplier(), currentLevel);
    return static_cast<uint64_t>(baseCost * multiplier);
}

void GrowthSystem::TryUpgrade(std::shared_ptr<User> user, int32_t type) {
    if (!user) return;

    int32_t currentLevel = 0;

    // 1. 타입 확인 및 현재 레벨 가져오기
    switch (type) {
        case 1:
            currentLevel = user->GetCpuLevel();
            break;  // CPU
        case 2:
            currentLevel = user->GetRamLevel();
            break;  // RAM
        case 3:
            currentLevel = user->GetNetworkLevel();
            break;  // Network
        default:
            SendFailure(user, type, "잘못된 하드웨어 타입입니다.");
            return;
    }

    // 2. 최대 레벨 체크
    if (currentLevel >= MAX_HARDWARE_LEVEL) {
        SendFailure(user, type, "이미 최대 레벨입니다.");
        return;
    }

    // 3. 비용 계산 (타입에 따라 기본 가격이 다름)
    uint64_t cost = CalculateCost(type, currentLevel);

    // 4. 크레딧 차감 (CPS 누적 크레딧 포함)
    if (!economySystem_ || !economySystem_->SpendMoney(user, cost)) {
        SendFailure(user, type, "크레딧이 부족합니다.");
        return;
    }

    // 5. [성공 처리] 레벨 증가

    int32_t newLevel = currentLevel + 1;
    if (type == 1)
        user->SetCpuLevel(newLevel);
    else if (type == 2)
        user->SetRamLevel(newLevel);
    else if (type == 3)
        user->SetNetworkLevel(newLevel);

    // 6. DB 저장 및 클라 응답
    HandleUpgradeSuccess(user, type, newLevel, cost);
}

void GrowthSystem::HandleUpgradeSuccess(std::shared_ptr<User> user, int32_t type, int32_t newLevel, uint64_t cost) {
    // A. DB 저장 (비동기)
    PersistenceManager::Instance().SaveHardwareGrowth(user->GetPlayerId(), user->GetCpuLevel(), user->GetRamLevel(),
                                                       user->GetNetworkLevel());

    // B. 성공 패킷 전송
    Protocol::S_UpgradeHardware res;
    res.set_success(true);
    res.set_hardware_type(type);
    res.set_new_level(newLevel);
    res.set_remain_credits(user->GetCredits());  // 남은 크레딧 동기화
    res.set_message("업그레이드 성공!");

    user->Send(Protocol::PacketId::S_UPGRADE_HARDWARE, res);
}

void GrowthSystem::SendFailure(std::shared_ptr<User> user, int32_t type, const std::string& msg) {
    Protocol::S_UpgradeHardware res;
    res.set_success(false);
    res.set_hardware_type(type);
    res.set_new_level(0);
    res.set_remain_credits(user->GetCredits());
    res.set_message(msg);

    user->Send(Protocol::PacketId::S_UPGRADE_HARDWARE, res);
}