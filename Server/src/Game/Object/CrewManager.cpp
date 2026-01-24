// Server/src/Game/Object/CrewManager.cpp
#include "CrewManager.h"

#include <iostream>

CrewManager::CrewManager() : nextCrewId_(1) {}

void CrewManager::Initialize() {
    // TODO: 서버 켜질 때 DB에서 기존 크루들 로딩
}

std::shared_ptr<Crew> CrewManager::CreateCrew(const std::string& name, uint64_t leaderId) {
    std::lock_guard<std::mutex> lock(mutex_);

    // 1. ID 채번
    int32_t newId = nextCrewId_++;

    // 2. 객체 생성
    auto newCrew = std::make_shared<Crew>(newId, name, leaderId);
    crews_[newId] = newCrew;

    std::cout << "[CrewManager] Created Crew: " << name << " (ID: " << newId << ", Leader: " << leaderId << ")"
              << std::endl;

    return newCrew;
}

bool CrewManager::RemoveCrew(int32_t crewId) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = crews_.find(crewId);
    if (it != crews_.end()) {
        std::cout << "[CrewManager] Removed Crew: " << it->second->GetName() << std::endl;
        crews_.erase(it);
        return true;
    }
    return false;
}

std::shared_ptr<Crew> CrewManager::GetCrew(int32_t crewId) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = crews_.find(crewId);
    if (it != crews_.end()) {
        return it->second;
    }
    return nullptr;
}