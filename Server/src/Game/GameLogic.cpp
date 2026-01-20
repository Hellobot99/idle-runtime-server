#include "GameLogic.h"
#include "Object/UserManager.h"
#include "Object/RoomManager.h"
#include "Object/CrewManager.h"
#include "Systems/EconomySystem.h"
#include "Systems/GrowthSystem.h"
#include "Systems/SocialSystem.h"
#include "Systems/MegaCorpSystem.h"
#include "../Persistence/PersistenceManager.h"
#include <iostream>

GameLogic::GameLogic(ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue, RoomManager& roomManager)
    : inputQueue_(inputQueue), roomManager_(roomManager)
{
    // 1. 매니저 생성
    userManager_ = std::make_unique<UserManager>();
    crewManager_ = std::make_unique<CrewManager>();

    // 2. 시스템 생성
    economySystem_ = std::make_unique<EconomySystem>();
    growthSystem_ = std::make_unique<GrowthSystem>();
    socialSystem_ = std::make_unique<SocialSystem>();
    megaCorpSystem_ = std::make_unique<MegaCorpSystem>();
    
    // (선택 사항) 시스템들에 매니저 주입이 필요하다면 여기서 Init 호출

    std::cout << "[GameLogic] Initialized Managers and Systems." << std::endl;
}

GameLogic::~GameLogic()
{
    Stop();
}

void GameLogic::Stop()
{
    running_ = false;
}

void GameLogic::Run()
{
    running_ = true;
    std::cout << "[GameLogic] Thread Started." << std::endl;

    while (running_)
    {
        // 큐에서 작업 꺼내기
        std::unique_ptr<ICommand> cmd = nullptr;
        if (inputQueue_.Pop(cmd))
        {
            if (cmd)
            {
                cmd->Execute(*this); 
            }
        }
        else
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        // economySystem_->Update();

        // growthSystem_->Update();
    }
}