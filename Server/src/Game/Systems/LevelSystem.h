#pragma once
#include <memory>

#include "../DataManager.h"
#include "../Object/User.h"

class EconomySystem;
class LeaderboardManager;
class CrewManager;

class LevelSystem {
   public:
    LevelSystem() = default;

    // EconomySystem 연결
    void SetEconomySystem(EconomySystem* eco) { economySystem_ = eco; }

    // LeaderboardManager 연결
    void SetLeaderboardManager(LeaderboardManager* lb) { leaderboardManager_ = lb; }

    // CrewManager 연결
    void SetCrewManager(CrewManager* cm) { crewManager_ = cm; }

    // 경험치 획득 (자동 레벨업 체크 포함)
    void GainExp(std::shared_ptr<User> user, int64_t amount);

    // 레벨업 가능 여부 체크 및 처리
    bool TryLevelUp(std::shared_ptr<User> user);

    // 특정 레벨까지 필요한 총 경험치 반환
    int64_t GetRequiredExpForLevel(int32_t targetLevel);

   private:
    // 레벨업 처리 (보상 지급 + 클라이언트 알림)
    void ProcessLevelUp(std::shared_ptr<User> user, int32_t newLevel, const ExpData* expData);

    // 시스템 참조
    EconomySystem* economySystem_ = nullptr;
    LeaderboardManager* leaderboardManager_ = nullptr;
    CrewManager* crewManager_ = nullptr;
};
