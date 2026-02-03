#pragma once

#include <memory>
#include <string>

#include "../../Persistence/PersistenceManager.h"
#include "../DataManager.h"
#include "../Object/User.h"

class EconomySystem;
class LeaderboardManager;

class InfamySystem {
   public:
    InfamySystem() = default;
    ~InfamySystem() = default;

    void SetEconomySystem(EconomySystem* eco) { economySystem_ = eco; }
    void SetLeaderboardManager(LeaderboardManager* lb) { leaderboardManager_ = lb; }

    // 신분 세탁 (포맷)
    struct FormatResult {
        bool success = false;
        int32_t newInfamyLevel = 0;
        int64_t earnedPoints = 0;
        int64_t totalPoints = 0;
        std::string message;
    };
    FormatResult Format(std::shared_ptr<User> user);

    // 악명 스킬 구매
    struct BuySkillResult {
        bool success = false;
        int32_t skillId = 0;
        int64_t remainPoints = 0;
        std::string message;
    };
    BuySkillResult BuySkill(std::shared_ptr<User> user, int32_t skillId);

   private:
    EconomySystem* economySystem_ = nullptr;
    LeaderboardManager* leaderboardManager_ = nullptr;

    // START_LV_ADD 스킬 효과 합산
    int32_t CalculateStartLevel(std::shared_ptr<User> user);

    // 포맷 조건
    static constexpr int32_t FORMAT_REQUIRED_LEVEL = 100;
    static constexpr int32_t FORMAT_REQUIRED_CLEAR_ID = 7050;
    static constexpr int64_t FORMAT_BASE_POINTS = 10;
    static constexpr int64_t SKILL_COST = 1;  // 스킬 1개당 악명 포인트
};
