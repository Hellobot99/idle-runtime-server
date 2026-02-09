#include "WorldEventSystem.h"

#include <algorithm>
#include <iostream>

#include "../../Gen/Protocol.pb.h"
#include "Config/ConfigManager.h"
#include "../DataManager.h"
#include "../Object/UserManager.h"

// ============================================================
// Update (매 프레임 호출)
// ============================================================

void WorldEventSystem::Update(float dt, UserManager& userMgr) {
    // 데이터 시트에 이벤트가 없으면 동작하지 않음
    if (DataManager::Instance().GetAllWorldEvents().empty()) return;

    // 1. 만료된 이벤트 정리
    CheckExpiredEvents(userMgr);

    // 2. 스케줄링: 다음 이벤트 대기
    if (!scheduled_) {
        ScheduleNextEvent();
    }

    scheduleTimer_ += dt;

    if (scheduled_ && scheduleTimer_ >= nextEventDelay_) {
        int32_t eventType = PickRandomEventType();
        StartEvent(eventType, userMgr);

        scheduled_ = false;
        scheduleTimer_ = 0.0f;
    }
}

// ============================================================
// 가중치 기반 이벤트 타입 선택
// ============================================================

int32_t WorldEventSystem::PickRandomEventType() {
    const auto& events = DataManager::Instance().GetAllWorldEvents();

    // 총 가중치 계산
    int totalWeight = 0;
    for (const auto& ev : events) {
        totalWeight += ev.weight;
    }

    if (totalWeight <= 0) return events[0].eventType;

    std::uniform_int_distribution<int> dist(1, totalWeight);
    int roll = dist(rng_);

    int cumulative = 0;
    for (const auto& ev : events) {
        cumulative += ev.weight;
        if (roll <= cumulative) {
            return ev.eventType;
        }
    }

    return events.back().eventType;
}

// ============================================================
// 이벤트 발동
// ============================================================

void WorldEventSystem::StartEvent(int32_t eventType, UserManager& userMgr) {
    const WorldEventData* eventData = DataManager::Instance().GetWorldEvent(eventType);
    if (!eventData) {
        std::cerr << "[WorldEvent] Unknown event type: " << eventType << std::endl;
        return;
    }

    EventData event;
    event.eventId = nextEventId_++;
    event.eventType = eventType;
    event.startTime = std::chrono::steady_clock::now();
    event.eventName = eventData->name;
    event.description = eventData->description;
    event.creditMultiplier = eventData->creditMultiplier;

    // 지속 시간: minDuration ~ maxDuration 랜덤
    {
        std::uniform_int_distribution<int> dur(eventData->minDuration, eventData->maxDuration);
        event.durationSeconds = dur(rng_);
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
    data->set_remaining_seconds(event.durationSeconds);

    pkt.set_alert_message("[ALERT] " + event.eventName + " has started!");

    userMgr.Broadcast(Protocol::PacketId::S_WORLD_EVENT_START, pkt);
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
    }
}

// ============================================================
// 다음 이벤트 스케줄링 (config.ini에서 간격 읽기)
// ============================================================

void WorldEventSystem::ScheduleNextEvent() {
    int minInterval = ConfigManager::Instance().GetMinEventInterval();
    int maxInterval = ConfigManager::Instance().GetMaxEventInterval();

    std::uniform_int_distribution<int> dist(minInterval, maxInterval);
    nextEventDelay_ = static_cast<float>(dist(rng_));
    scheduleTimer_ = 0.0f;
    scheduled_ = true;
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

int32_t WorldEventSystem::GetRemainingSeconds(const EventData& event) const {
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - event.startTime).count();
    int32_t remaining = event.durationSeconds - static_cast<int32_t>(elapsed);
    return remaining > 0 ? remaining : 0;
}
