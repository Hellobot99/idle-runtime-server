#pragma once
#include <atomic>
#include <memory>
#include <thread>

#include "../Network/Command.h"
#include "../Utils/ThreadSafeQueue.h"
#include "Object/CrewManager.h"

class UserManager;
class RoomManager;
class CrewManager;
class EconomySystem;
class GrowthSystem;
class SocialSystem;
class MegaCorpSystem;

class GameLogic {
   public:
    // [수정] 생성자 파라미터에서 RoomManager 제거
    GameLogic(ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue);
    ~GameLogic();

    void Run();
    void Stop();

    // [중요] 여기서 RoomManager를 생성합니다.
    void Initialize();

    // [추가] 커맨드들이 사용할 접근자
    RoomManager* GetRoomManager() {
        return roomManager_.get();
    }
    CrewManager* GetCrewManager() {
        return crewManager_.get();
    }
    UserManager* GetUserManager() {
        return userManager_.get();
    }

   private:
    ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue_;
    std::atomic<bool> running_;

    // 매니저들 (소유권 가짐)
    std::unique_ptr<UserManager> userManager_;
    std::unique_ptr<RoomManager> roomManager_;
    std::unique_ptr<CrewManager> crewManager_;

    // 시스템들
    std::unique_ptr<EconomySystem> economySystem_;
    std::unique_ptr<GrowthSystem> growthSystem_;
    std::unique_ptr<SocialSystem> socialSystem_;
    std::unique_ptr<MegaCorpSystem> megaCorpSystem_;
};