#include "GameLogic.h"

#include <chrono>
#include <iostream>

#include "../Network/Server.h"
#include "../Persistence/PersistenceManager.h"
#include "DataManager.h"
#include "Object/CrewManager.h"
#include "Object/RoomManager.h"
#include "Object/UserManager.h"
#include "Systems/EconomySystem.h"
#include "Systems/GrowthSystem.h"
#include "Systems/LevelSystem.h"
#include "Systems/MegaCorpSystem.h"
#include "Systems/InfamySystem.h"
#include "Systems/DailyDungeonSystem.h"
#include "Systems/SocialSystem.h"
#include "Systems/WorldEventSystem.h"
#include "Systems/AchievementSystem.h"
#include "Systems/LeaderboardManager.h"

extern Server* g_Server;

GameLogic::GameLogic(ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue) : inputQueue_(inputQueue) {
    // 1. 매니저 생성
    userManager_ = std::make_unique<UserManager>();
    crewManager_ = std::make_unique<CrewManager>();

    // 2. 시스템 생성 (주의: LevelSystem을 먼저 생성 후 EconomySystem에 전달)
    levelSystem_ = std::make_unique<LevelSystem>();
    economySystem_ = std::make_unique<EconomySystem>(levelSystem_.get());
    growthSystem_ = std::make_unique<GrowthSystem>();
    socialSystem_ = std::make_unique<SocialSystem>();
    megaCorpSystem_ = std::make_unique<MegaCorpSystem>();
    infamySystem_ = std::make_unique<InfamySystem>();
    dailyDungeonSystem_ = std::make_unique<DailyDungeonSystem>();
    worldEventSystem_ = std::make_unique<WorldEventSystem>();
    achievementSystem_ = std::make_unique<AchievementSystem>();
    leaderboardManager_ = std::make_unique<LeaderboardManager>();

    // 3. 시스템 간 연결 설정
    megaCorpSystem_->SetEconomySystem(economySystem_.get());
    megaCorpSystem_->SetSocialSystem(socialSystem_.get());
    economySystem_->SetWorldEventSystem(worldEventSystem_.get());
    growthSystem_->SetEconomySystem(economySystem_.get());
    levelSystem_->SetEconomySystem(economySystem_.get());
    dailyDungeonSystem_->SetEconomySystem(economySystem_.get());
    achievementSystem_->SetEconomySystem(economySystem_.get());
    infamySystem_->SetEconomySystem(economySystem_.get());

    // 리더보드 매니저 연결
    levelSystem_->SetLeaderboardManager(leaderboardManager_.get());
    economySystem_->SetLeaderboardManager(leaderboardManager_.get());
    infamySystem_->SetLeaderboardManager(leaderboardManager_.get());
}

GameLogic::~GameLogic() {
    Stop();
}

void GameLogic::Stop() {
    running_ = false;
}

void GameLogic::Initialize() {
    DataManager::Instance().Initialize();
    roomManager_ = std::make_unique<RoomManager>();
    roomManager_->Initialize();
    crewManager_->Initialize();

    // 리더보드: Redis 연결
    leaderboardManager_->Initialize(&PersistenceManager::Instance().GetRedisClient());
}

void GameLogic::Run() {
    running_ = true;

    // [Time] 1. 시간 측정을 위한 변수 초기화 (고해상도 시계)
    auto lastTime = std::chrono::steady_clock::now();

    while (running_) {
        // [Time] 2. Delta Time (dt) 계산: 지난 프레임부터 흐른 시간(초 단위)
        auto currentTime = std::chrono::steady_clock::now();
        std::chrono::duration<float> elapsed = currentTime - lastTime;
        float dt = elapsed.count();
        lastTime = currentTime;

        // -------------------------------------------------------
        // [Command] 큐에서 요청 처리
        // -------------------------------------------------------
        std::unique_ptr<ICommand> cmd = nullptr;

        if (inputQueue_.Pop(cmd)) {
            if (cmd) {
                cmd->Execute(*this);
            }
        } else {
            // CPU 과부하 방지를 위해 일감이 없을 땐 아주 살짝 대기
            // (단, sleep 시간이 너무 길면 dt 계산에 오차가 생길 수 있음)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        // -------------------------------------------------------
        // [Update] 시스템 로직 실행 (매 프레임 호출)
        // -------------------------------------------------------

        // 경제 시스템: 5초마다 돈 지급 체크
        if (economySystem_) {
            economySystem_->Update(dt, *userManager_);
        }

        // 월드 이벤트 시스템: 이벤트 스케줄링 및 만료 체크
        if (worldEventSystem_) {
            worldEventSystem_->Update(dt, *userManager_);
        }
    }
}