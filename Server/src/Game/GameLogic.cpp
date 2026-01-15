#include "GameLogic.h"
#include <iostream>
#include <chrono>
#include <thread>

// 실제 구현부에서는 각 클래스의 헤더를 모두 include 해야 합니다.
#include "Game/Object/UserManager.h"
#include "Game/Object/RoomManager.h"
#include "Game/Object/CrewManager.h"
#include "Game/Systems/EconomySystem.h"
#include "Game/Systems/GrowthSystem.h"
#include "Game/Systems/SocialSystem.h"
#include "Game/Systems/MegaCorpSystem.h"

GameLogic::GameLogic()
{
    // 1. 매니저 생성 (데이터 저장소)
    userManager_ = std::make_unique<UserManager>();
    roomManager_ = std::make_unique<RoomManager>();
    crewManager_ = std::make_unique<CrewManager>();

    // 2. 시스템 생성 (로직 처리기)
    economySystem_ = std::make_unique<EconomySystem>();
    growthSystem_ = std::make_unique<GrowthSystem>();
    socialSystem_ = std::make_unique<SocialSystem>();
    megaCorpSystem_ = std::make_unique<MegaCorpSystem>();

    std::cout << "[GameLogic] Initialized Managers and Systems." << std::endl;
}

GameLogic::~GameLogic()
{
    // unique_ptr이 알아서 메모리 해제함
}

void GameLogic::Stop()
{
    isRunning_ = false;
}

void GameLogic::Run()
{
    isRunning_ = true;
    std::cout << "[GameLogic] Main Loop Started." << std::endl;

    // 시간 측정을 위한 시계
    auto lastTime = std::chrono::high_resolution_clock::now();

    while (isRunning_)
    {
        // 1. 델타 타임(dt) 계산
        auto currentTime = std::chrono::high_resolution_clock::now();
        std::chrono::duration<float> elapsed = currentTime - lastTime;
        float dt = elapsed.count(); // 초 단위 (예: 0.016s)
        lastTime = currentTime;

        // 2. 게임 로직 처리
        ProcessGameLogic(dt);

        // 3. CPU 폭주 방지 (Sleep)
        // 약 60FPS(16ms) 혹은 서버 부하에 맞춰 조절
        // 실제 고성능 서버에서는 정밀한 타이머를 쓰지만, 임시 구현엔 Sleep이 적합
        std::this_thread::sleep_for(std::chrono::milliseconds(1)); 
    }

    std::cout << "[GameLogic] Main Loop Stopped." << std::endl;
}

void GameLogic::ProcessGameLogic(float dt)
{
    // [시스템 업데이트 순서가 중요할 수 있음]

    // 예: 경제 시스템이 먼저 돌아가야 경매장 시간이 만료되고, 
    // 그 다음 유저 데이터가 저장되는 식이라면 순서를 조정해야 함.

    // 1. 데이터 매니저 업데이트 (필요한 경우)
    // 예: 접속 종료된 유저 정리 등
    if(userManager_) userManager_->Update(dt);
    if(roomManager_) roomManager_->Update(dt);
    if(crewManager_) crewManager_->Update(dt);

    // 2. 컨텐츠 시스템 업데이트
    // EconomySystem은 UserManager의 데이터가 필요하므로 인자로 넘김
    if(economySystem_) economySystem_->Update(dt, *userManager_);
    
    if(growthSystem_) growthSystem_->Update(dt);
    if(socialSystem_) socialSystem_->Update(dt);
    if(megaCorpSystem_) megaCorpSystem_->Update(dt);
}