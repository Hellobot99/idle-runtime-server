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

    void CreateCrew(const std::string& name, uint64_t leaderId, const std::string& notice, uint64_t sessionId,
                    class UserManager* userManager);
    std::shared_ptr<Crew> GetCrew(int32_t crewId);
    std::vector<std::shared_ptr<Crew>> GetAllCrews();

   private:
    std::mutex mutex_;
    std::map<int32_t, std::shared_ptr<Crew>> crews_;
    std::atomic<int32_t> nextCrewId_;
};