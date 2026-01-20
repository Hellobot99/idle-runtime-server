#pragma once
#include <memory>
#include <thread>
#include <atomic>
#include <vector>

#include "../Utils/ThreadSafeQueue.h"
#include "../Network/Command.h"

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
    GameLogic(ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue, RoomManager& roomManager);
    ~GameLogic();

    void Run();
    void Stop();

    UserManager& GetUserManager() { return *userManager_; }
    RoomManager* GetRoomManager() { return &roomManager_; }
    CrewManager& GetCrewManager() { return *crewManager_; }

private:
    void ProcessGameLogic(float dt);

private:
    std::atomic<bool> running_{false};

    ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue_;
    RoomManager& roomManager_;

    // [데이터 매니저]
    std::unique_ptr<UserManager> userManager_;
    std::unique_ptr<CrewManager> crewManager_;

    // [시스템]
    std::unique_ptr<EconomySystem> economySystem_;
    std::unique_ptr<GrowthSystem> growthSystem_;
    std::unique_ptr<SocialSystem> socialSystem_;
    std::unique_ptr<MegaCorpSystem> megaCorpSystem_;
};