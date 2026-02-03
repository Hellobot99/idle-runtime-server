#pragma once
#include <atomic>
#include <memory>
#include <thread>

#include "../Network/Command.h"
#include "../Utils/ThreadSafeQueue.h"
#include "Object/CrewManager.h"

// 전방 선언
class UserManager;
class RoomManager;
class CrewManager;
class EconomySystem;
class GrowthSystem;
class LevelSystem;
class SocialSystem;
class MegaCorpSystem;
class InfamySystem;
class DailyDungeonSystem;
class WorldEventSystem;
class AchievementSystem;
class LeaderboardManager;

class GameLogic {
   public:
    GameLogic(ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue);
    ~GameLogic();

    void Run();
    void Stop();

    void Initialize();

    // ---------------------------------------------------------
    // [1] 매니저 접근자
    // ---------------------------------------------------------
    RoomManager* GetRoomManager() {
        return roomManager_.get();
    }
    CrewManager* GetCrewManager() {
        return crewManager_.get();
    }
    UserManager* GetUserManager() {
        return userManager_.get();
    }

    // ---------------------------------------------------------
    // [2] 시스템 접근자
    // ---------------------------------------------------------
    GrowthSystem* GetGrowthSystem() {
        return growthSystem_.get();
    }

    EconomySystem* GetEconomySystem() {
        return economySystem_.get();
    }

    LevelSystem* GetLevelSystem() {
        return levelSystem_.get();
    }

    MegaCorpSystem* GetMegaCorpSystem() {
        return megaCorpSystem_.get();
    }

    SocialSystem* GetSocialSystem() {
        return socialSystem_.get();
    }

    InfamySystem* GetInfamySystem() {
        return infamySystem_.get();
    }

    DailyDungeonSystem* GetDailyDungeonSystem() {
        return dailyDungeonSystem_.get();
    }

    WorldEventSystem* GetWorldEventSystem() {
        return worldEventSystem_.get();
    }

    AchievementSystem* GetAchievementSystem() {
        return achievementSystem_.get();
    }

    LeaderboardManager* GetLeaderboardManager() {
        return leaderboardManager_.get();
    }

    void HandleChangeNickname(uint32_t sessionId, const std::string& newNickname);

   private:
    ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue_;
    std::atomic<bool> running_;

    std::unique_ptr<UserManager> userManager_;
    std::unique_ptr<RoomManager> roomManager_;
    std::unique_ptr<CrewManager> crewManager_;

    std::unique_ptr<EconomySystem> economySystem_;
    std::unique_ptr<GrowthSystem> growthSystem_;
    std::unique_ptr<LevelSystem> levelSystem_;
    std::unique_ptr<SocialSystem> socialSystem_;
    std::unique_ptr<MegaCorpSystem> megaCorpSystem_;
    std::unique_ptr<InfamySystem> infamySystem_;
    std::unique_ptr<DailyDungeonSystem> dailyDungeonSystem_;
    std::unique_ptr<WorldEventSystem> worldEventSystem_;
    std::unique_ptr<AchievementSystem> achievementSystem_;
    std::unique_ptr<LeaderboardManager> leaderboardManager_;
};