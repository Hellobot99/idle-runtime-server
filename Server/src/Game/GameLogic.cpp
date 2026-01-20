#include "GameLogic.h"
#include "Object/UserManager.h"
#include "Object/RoomManager.h"
#include "Object/CrewManager.h"
#include "Systems/EconomySystem.h"
#include "Systems/GrowthSystem.h"
#include "Systems/SocialSystem.h"
#include "Systems/MegaCorpSystem.h"
#include "../Persistence/PersistenceManager.h"
#include "../Network/Server.h"
#include <iostream>

extern Server* g_Server;

// [수정] 생성자: RoomManager 인자 제거
GameLogic::GameLogic(ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue)
    : inputQueue_(inputQueue) 
    // roomManager_(...) 초기화 리스트 제거 (Initialize에서 할 것임)
{
    // 1. 매니저 생성 (RoomManager 제외, 나머지는 여기서 해도 됨)
    userManager_ = std::make_unique<UserManager>();
    crewManager_ = std::make_unique<CrewManager>();

    // 2. 시스템 생성
    economySystem_ = std::make_unique<EconomySystem>();
    growthSystem_ = std::make_unique<GrowthSystem>();
    socialSystem_ = std::make_unique<SocialSystem>();
    megaCorpSystem_ = std::make_unique<MegaCorpSystem>();

    std::cout << "[GameLogic] Managers (User/Crew) and Systems created." << std::endl;
}

GameLogic::~GameLogic()
{
    Stop();
}

void GameLogic::Stop()
{
    running_ = false;
}

// [핵심] RoomManager는 여기서 초기화
void GameLogic::Initialize() {
    roomManager_ = std::make_unique<RoomManager>();
    roomManager_->Initialize(); // RoomManager 내부의 Initialize (1번방 생성 등) 호출
    
    std::cout << "[GameLogic] RoomManager Initialized." << std::endl;
}

void GameLogic::Run()
{
    running_ = true;
    std::cout << "[GameLogic] Thread Started." << std::endl;

    while (running_)
    {
        // 큐에서 작업 꺼내기
        std::unique_ptr<ICommand> cmd = nullptr;
        
        // Non-blocking Pop 사용 (대기 시간 최소화)
        if (inputQueue_.Pop(cmd))
        {
            if (cmd)
            {
                cmd->Execute(*this); 
            }
        }
        else
        {
            // CPU 점유율 방지용 잠깐 대기
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        // 시스템 업데이트 루프 (필요하면 주석 해제)
        // economySystem_->Update();
        // growthSystem_->Update();
    }
}

void GameLogic::SendGlobalNotice(const std::string& msg, const std::string& type)
{
    Protocol::S_Notice pkt;
    pkt.set_notice_text(msg);
    pkt.set_notice_type(type); // "ALERT", "CHAT" 등을 직접 넣음

    if (g_Server) {
        g_Server->Broadcast(Protocol::PacketId::S_NOTICE, pkt);
    }
}