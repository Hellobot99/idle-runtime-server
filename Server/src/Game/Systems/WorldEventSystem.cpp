#include "WorldEventSystem.h"

#include <algorithm>
#include <iostream>

#include "../../Gen/Protocol.pb.h"
#include "../Object/UserManager.h"

// ============================================================
// Update (매 프레임 호출)
// ============================================================

void WorldEventSystem::Update(float dt, UserManager& userMgr) {
    // 1. 만료된 이벤트 정리
    CheckExpiredEvents(userMgr);

    // 2. 스케줄링: 다음 이벤트 대기
    if (!scheduled_) {
        ScheduleNextEvent();
    }

    scheduleTimer_ += dt;

    if (scheduled_ && scheduleTimer_ >= nextEventDelay_) {
        // 이벤트 타입 랜덤 결정
        // 보안 소탕(40%), 취약점 발견(40%), 특별 이벤트(20%)
        std::uniform_int_distribution<int> typeDist(1, 100);
        int roll = typeDist(rng_);

        int32_t eventType;
        if (roll <= 40) {
            eventType = EVENT_SECURITY_SWEEP;
        } else if (roll <= 80) {
            eventType = EVENT_VULNERABILITY;
        } else {
            eventType = EVENT_SPECIAL;
        }

        StartEvent(eventType, userMgr);

        scheduled_ = false;
        scheduleTimer_ = 0.0f;
    }
}

// ============================================================
// 이벤트 발동
// ============================================================

void WorldEventSystem::StartEvent(int32_t eventType, UserManager& userMgr) {
    EventData event;
    event.eventId = nextEventId_++;
    event.eventType = eventType;
    event.startTime = std::chrono::steady_clock::now();

    switch (eventType) {
        case EVENT_SECURITY_SWEEP:
            event.eventName = "Security Sweep";
            event.description = "System security scan in progress. Efficiency reduced.";
            event.creditMultiplier = 0.5;
            event.dropRateMultiplier = 0.7;
            // 1~2시간 → 테스트 편의상 60~120초
            {
                std::uniform_int_distribution<int> dur(60, 120);
                event.durationSeconds = dur(rng_);
            }
            break;

        case EVENT_VULNERABILITY:
            event.eventName = "Vulnerability Found";
            event.description = "MainFrame firewall compromised! Double credits!";
            event.creditMultiplier = 2.0;
            event.dropRateMultiplier = 1.5;
            // 10~30분 → 테스트 편의상 30~60초
            {
                std::uniform_int_distribution<int> dur(30, 60);
                event.durationSeconds = dur(rng_);
            }
            break;

        case EVENT_SPECIAL:
            event.eventName = "Special Operation";
            event.description = "Special event active! Bonus rewards for all hackers!";
            event.creditMultiplier = 1.5;
            event.dropRateMultiplier = 2.0;
            // 테스트: 45~90초
            {
                std::uniform_int_distribution<int> dur(45, 90);
                event.durationSeconds = dur(rng_);
            }
            break;
    }

    // 활성 목록에 추가
    {
        std::lock_guard<std::mutex> lock(mutex_);
        activeEvents_.push_back(event);
    }

    // 전체 유저에게 브로드캐스트
    Protocol::S_WorldEventStart pkt;
    auto* data = pkt.mutable_event_data();
    data->set_event_id(event.eventId);
    data->set_event_type(event.eventType);
    data->set_event_name(event.eventName);
    data->set_description(event.description);
    data->set_credit_multiplier(event.creditMultiplier);
    data->set_drop_rate_multiplier(event.dropRateMultiplier);
    data->set_remaining_seconds(event.durationSeconds);

    std::string alertMsg;
    switch (eventType) {
        case EVENT_SECURITY_SWEEP:
            alertMsg = "[ALERT] Security sweep initiated! Lay low!";
            break;
        case EVENT_VULNERABILITY:
            alertMsg = "[ALERT] MainFrame firewall compromised! Double credits!";
            break;
        case EVENT_SPECIAL:
            alertMsg = "[ALERT] Special operation active! Move in NOW!";
            break;
    }
    pkt.set_alert_message(alertMsg);

    userMgr.Broadcast(Protocol::PacketId::S_WORLD_EVENT_START, pkt);

    std::cout << "[WorldEvent] Started: " << event.eventName
              << " (ID=" << event.eventId
              << ", duration=" << event.durationSeconds << "s"
              << ", credit=" << event.creditMultiplier << "x"
              << ", drop=" << event.dropRateMultiplier << "x)" << std::endl;
}

// ============================================================
// 만료 이벤트 종료
// ============================================================

void WorldEventSystem::CheckExpiredEvents(UserManager& userMgr) {
    auto now = std::chrono::steady_clock::now();
    std::vector<EventData> expired;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = activeEvents_.begin();
        while (it != activeEvents_.end()) {
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - it->startTime).count();
            if (elapsed >= it->durationSeconds) {
                expired.push_back(*it);
                it = activeEvents_.erase(it);
            } else {
                ++it;
            }
        }
    }

    // 종료 브로드캐스트 (lock 밖에서)
    for (const auto& event : expired) {
        Protocol::S_WorldEventEnd pkt;
        pkt.set_event_id(event.eventId);
        pkt.set_message(event.eventName + " has ended.");

        userMgr.Broadcast(Protocol::PacketId::S_WORLD_EVENT_END, pkt);

        std::cout << "[WorldEvent] Ended: " << event.eventName
                  << " (ID=" << event.eventId << ")" << std::endl;
    }
}

// ============================================================
// 다음 이벤트 스케줄링
// ============================================================

void WorldEventSystem::ScheduleNextEvent() {
    // 다음 이벤트까지 60~180초 (테스트용 짧은 간격)
    std::uniform_int_distribution<int> dist(60, 180);
    nextEventDelay_ = static_cast<float>(dist(rng_));
    scheduleTimer_ = 0.0f;
    scheduled_ = true;

    std::cout << "[WorldEvent] Next event in " << static_cast<int>(nextEventDelay_) << "s" << std::endl;
}

// ============================================================
// 쿼리 API
// ============================================================

std::vector<WorldEventSystem::EventData> WorldEventSystem::GetActiveEvents() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return activeEvents_;
}

double WorldEventSystem::GetCreditMultiplier() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (activeEvents_.empty()) return 1.0;

    double multiplier = 1.0;
    for (const auto& event : activeEvents_) {
        multiplier *= event.creditMultiplier;
    }
    return multiplier;
}

double WorldEventSystem::GetDropRateMultiplier() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (activeEvents_.empty()) return 1.0;

    double multiplier = 1.0;
    for (const auto& event : activeEvents_) {
        multiplier *= event.dropRateMultiplier;
    }
    return multiplier;
}

int32_t WorldEventSystem::GetRemainingSeconds(const EventData& event) const {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - event.startTime).count();
    int32_t remaining = event.durationSeconds - static_cast<int32_t>(elapsed);
    return remaining > 0 ? remaining : 0;
}
