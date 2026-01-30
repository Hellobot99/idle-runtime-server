#pragma once
#include <chrono>
#include <cstdint>
#include <mutex>
#include <random>
#include <string>
#include <vector>

class UserManager;

class WorldEventSystem {
   public:
    // 이벤트 타입
    static constexpr int32_t EVENT_SECURITY_SWEEP = 0;   // 보안 소탕 (효율 감소)
    static constexpr int32_t EVENT_VULNERABILITY = 1;     // 취약점 발견 (보상 증가)
    static constexpr int32_t EVENT_SPECIAL = 2;           // 특별 이벤트 (테마 보너스)

    // 이벤트 데이터
    struct EventData {
        int32_t eventId = 0;
        int32_t eventType = 0;
        std::string eventName;
        std::string description;
        double creditMultiplier = 1.0;
        double dropRateMultiplier = 1.0;
        int32_t durationSeconds = 0;
        std::chrono::steady_clock::time_point startTime;
    };

    WorldEventSystem() = default;
    ~WorldEventSystem() = default;

    // GameLogic::Run()에서 매 프레임 호출
    void Update(float dt, UserManager& userMgr);

    // 현재 활성 이벤트 목록
    std::vector<EventData> GetActiveEvents() const;

    // 현재 크레딧 배율 (모든 활성 이벤트 합산)
    double GetCreditMultiplier() const;

    // 현재 드랍률 배율 (모든 활성 이벤트 합산)
    double GetDropRateMultiplier() const;

   private:
    // 새 이벤트 발동
    void StartEvent(int32_t eventType, UserManager& userMgr);

    // 만료된 이벤트 종료
    void CheckExpiredEvents(UserManager& userMgr);

    // 다음 이벤트까지 대기 시간 결정
    void ScheduleNextEvent();

    // 남은 시간(초) 계산
    int32_t GetRemainingSeconds(const EventData& event) const;

   private:
    mutable std::mutex mutex_;

    // 활성 이벤트 목록
    std::vector<EventData> activeEvents_;

    // 이벤트 ID 발급용
    int32_t nextEventId_ = 1;

    // 스케줄링 타이머
    float scheduleTimer_ = 0.0f;
    float nextEventDelay_ = 0.0f;   // 다음 이벤트까지 남은 시간(초)
    bool scheduled_ = false;

    // RNG
    std::mt19937 rng_{std::random_device{}()};
};
