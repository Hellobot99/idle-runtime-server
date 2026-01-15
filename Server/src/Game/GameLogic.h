#pragma once

#include <memory>
#include <atomic>

class UserManager;
class RoomManager;
class CrewManager;

class EconomySystem;
class GrowthSystem;
class SocialSystem;
class MegaCorpSystem;

class GameLogic
{
public:
    GameLogic();
    ~GameLogic();

    void Run();
    void Stop();

    UserManager& GetUserManager() { return *userManager_; }
    RoomManager& GetRoomManager() { return *roomManager_; }
    CrewManager& GetCrewManager() { return *crewManager_; }

private:
    void ProcessGameLogic(float dt);

private:
    std::atomic<bool> isRunning_{false};

    // [데이터 매니저]
    std::unique_ptr<UserManager> userManager_;
    std::unique_ptr<RoomManager> roomManager_;
    std::unique_ptr<CrewManager> crewManager_;

    // [시스템]
    std::unique_ptr<EconomySystem> economySystem_;
    std::unique_ptr<GrowthSystem> growthSystem_;
    std::unique_ptr<SocialSystem> socialSystem_;
    std::unique_ptr<MegaCorpSystem> megaCorpSystem_;
};