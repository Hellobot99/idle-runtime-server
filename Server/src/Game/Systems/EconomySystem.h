#pragma once
#include <memory>

#include "../../Persistence/PersistenceManager.h"
#include "../Object/UserManager.h"

class LevelSystem;
class WorldEventSystem;
class LeaderboardManager;

class EconomySystem {
   public:
    EconomySystem(LevelSystem* levelSystem);
    ~EconomySystem() = default;

    // [메인 루프] GameLogic에서 매 프레임 호출
    // dt: 지난 프레임과의 시간 차 (Delta Time)
    void Update(float dt, UserManager& userMgr);

    // 월드 이벤트 시스템 연결
    void SetWorldEventSystem(WorldEventSystem* wes) { worldEventSystem_ = wes; }

    // LeaderboardManager 연결
    void SetLeaderboardManager(LeaderboardManager* lb) { leaderboardManager_ = lb; }

    // [공용 API] 돈 벌기 (퀘스트 완료, 아이템 판매 등)
    // sendPacket=false 시 S_UPDATE_GOODS 전송 생략 (호출자가 직접 전송)
    bool EarnMoney(std::shared_ptr<User> user, int64_t amount, bool sendPacket = true);

    // [공용 API] 돈 쓰기 (상점 구매, 업그레이드 등)
    // return: 잔액이 충분하면 차감 후 true, 부족하면 false
    bool SpendMoney(std::shared_ptr<User> user, int64_t amount);

    // [CPS 온디맨드] 현재까지 누적된 크레딧을 계산하여 적용
    // return: 적용된 크레딧 증가량
    uint64_t ApplyAccumulatedCredits(std::shared_ptr<User> user);

    // [오프라인 보상] 로그인 시 오프라인 동안의 크레딧 계산 및 지급
    struct OfflineRewardResult {
        bool hasReward = false;
        int64_t offlineSeconds = 0;
        uint64_t earnedCredits = 0;
        double cpsUsed = 0.0;
        double efficiency = 0.5;  // 기본 50%
        std::string message;
    };
    OfflineRewardResult ProcessOfflineReward(std::shared_ptr<User> user);

    // [수동 클릭] 5초 배치 처리 (최대 50회)
    struct ManualClickResult {
        bool success = false;
        uint64_t earnedCredits = 0;
        int32_t processedClicks = 0;
        int64_t expDelta = 0;
        int32_t levelDelta = 0;
        std::string message;
    };
    ManualClickResult ProcessManualClickBatch(std::shared_ptr<User> user, int32_t clickCount);

   private:
    // [내부 로직] 접속 중인 유저들에게 자원 지급 (자동 채굴)
    void ProcessPassiveIncome(UserManager& userMgr);

    // [내부 로직] 유저 스펙(CPU/RAM) 기반 채굴량 계산
    int64_t CalculateIncomePerTick(std::shared_ptr<User> user);

   private:
    // 채굴 주기 타이머
    float incomeTimer_ = 0.0f;

    // 채굴 간격 (예: 5초마다 자원 지급)
    const float INCOME_INTERVAL = 5.0f;

    // 레벨 시스템 참조 (경험치 지급용)
    LevelSystem* levelSystem_ = nullptr;

    // 월드 이벤트 시스템 참조 (배율 적용용)
    WorldEventSystem* worldEventSystem_ = nullptr;

    // 리더보드 매니저 참조
    LeaderboardManager* leaderboardManager_ = nullptr;
};