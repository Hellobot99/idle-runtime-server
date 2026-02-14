#pragma once
#include <cmath>
#include <memory>

#include "../../Gen/Protocol.pb.h"
#include "../../Persistence/PersistenceManager.h"
#include "../Object/User.h"

class EconomySystem;

class GrowthSystem {
   public:
    GrowthSystem() = default;

    // EconomySystem 연결
    void SetEconomySystem(EconomySystem* eco) { economySystem_ = eco; }

    // [메인 로직] 업그레이드 시도
    void TryUpgrade(std::shared_ptr<User> user, int32_t type);

    // [보조] 다음 레벨 비용 계산 (부품 타입에 따라 기본 가격 다름)
    uint64_t CalculateCost(int32_t type, int32_t currentLevel);

   private:
    void HandleUpgradeSuccess(std::shared_ptr<User> user, int32_t type, int32_t newLevel, uint64_t cost);
    void SendFailure(std::shared_ptr<User> user, int32_t type, const std::string& msg);

   private:
    // 시스템 참조
    EconomySystem* economySystem_ = nullptr;

    // 하드웨어 최대 레벨
    static constexpr int32_t MAX_HARDWARE_LEVEL = 100;
};