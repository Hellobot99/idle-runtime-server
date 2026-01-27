#pragma once
#include <cmath>
#include <memory>

#include "../../Gen/Protocol.pb.h"
#include "../../Persistence/PersistenceManager.h"
#include "../Object/User.h"

class GrowthSystem {
   public:
    GrowthSystem() = default;

    // [메인 로직] 업그레이드 시도
    void TryUpgrade(std::shared_ptr<User> user, int32_t type);

    // [보조] 다음 레벨 비용 계산
    uint64_t CalculateCost(int32_t currentLevel);

   private:
    void HandleUpgradeSuccess(std::shared_ptr<User> user, int32_t type, int32_t newLevel, uint64_t cost);
    void SendFailure(std::shared_ptr<User> user, int32_t type, const std::string& msg);

   private:
    // 밸런스 상수
    const uint64_t BASE_COST = 100;      // 1레벨 비용
    const double COST_MULTIPLIER = 1.5;  // 레벨당 1.5배 증가
};