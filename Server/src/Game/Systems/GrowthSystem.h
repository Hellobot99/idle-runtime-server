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
    // 밸런스 상수
    const uint64_t CPU_BASE_COST = 100;      // CPU 기본 가격
    const uint64_t NETWORK_BASE_COST = 200;  // Network 기본 가격
    const uint64_t RAM_BASE_COST = 500;      // RAM 기본 가격
    const double COST_MULTIPLIER = 1.15;     // 레벨당 1.15배 증가

    // 시스템 참조
    EconomySystem* economySystem_ = nullptr;
};