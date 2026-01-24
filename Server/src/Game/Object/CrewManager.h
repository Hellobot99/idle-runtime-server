#pragma once
#include <atomic>
#include <map>
#include <memory>
#include <mutex>

#include "Crew.h"

class CrewManager {
   public:
    CrewManager();
    ~CrewManager() = default;

    void Initialize();
    bool RemoveCrew(int32_t crewId);

    std::shared_ptr<Crew> CreateCrew(const std::string& name, uint64_t leaderId);
    std::shared_ptr<Crew> GetCrew(int32_t crewId);

   private:
    std::mutex mutex_;
    std::map<int32_t, std::shared_ptr<Crew>> crews_;
    std::atomic<int32_t> nextCrewId_;
};