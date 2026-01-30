#include "CrewManager.h"

#include <iostream>

#include "../../Network/Server.h"
#include "../../Persistence/DBConnectionPool.h"
#include "../../Persistence/DataAccess/UserDAO.h"
#include "../../Persistence/PersistenceManager.h"

extern Server* g_Server;

CrewManager::CrewManager() : nextCrewId_(1) {}

void CrewManager::Initialize() {
    // 서버 시작 시 DB에서 기존 크루들 로딩
    sql::Connection* con = DBConnectionPool::Instance().Borrow();
    if (!con) {
        std::cerr << "[CrewManager] Failed to borrow DB connection for initialization!" << std::endl;
        return;
    }

    try {
        // DB에서 모든 크루 데이터 로드
        std::vector<CrewData> crewDataList = UserDAO::LoadAllCrews(con);

        std::lock_guard<std::mutex> lock(mutex_);

        for (const auto& crewData : crewDataList) {
            // Crew 객체 생성
            auto crew = std::make_shared<Crew>(crewData.crewId, crewData.name, crewData.leaderId);
            crew->SetNotice(crewData.notice);
            crew->SetCrewLevel(crewData.crewLevel);
            crew->SetCrewExp(crewData.crewExp);
            crew->SetTotalDonations(crewData.totalDonations);

            // 멤버 추가 (리더는 생성자에서 자동 추가되므로, 나머지 멤버들만 추가)
            for (uint64_t memberId : crewData.memberIds) {
                if (memberId != crewData.leaderId) {
                    auto roleIt = crewData.memberRoles.find(memberId);
                    Protocol::CrewRole role = Protocol::ROLE_MEMBER;
                    if (roleIt != crewData.memberRoles.end()) {
                        role = static_cast<Protocol::CrewRole>(roleIt->second);
                    }
                    crew->AddMember(memberId, role);
                }
            }

            // 메모리에 등록
            crews_[crewData.crewId] = crew;

            // nextCrewId_ 업데이트 (가장 큰 ID + 1로 설정)
            if (crewData.crewId >= nextCrewId_) {
                nextCrewId_ = crewData.crewId + 1;
            }
        }

        std::cout << "[CrewManager] Loaded " << crews_.size() << " crews from DB." << std::endl;
    } catch (std::exception& e) {
        std::cerr << "[CrewManager] Initialize Error: " << e.what() << std::endl;
    }

    DBConnectionPool::Instance().Return(con);
}

void CrewManager::CreateCrew(const std::string& name, uint64_t leaderId, const std::string& notice,
                             uint64_t sessionId, UserManager* userManager) {
    std::cout << "[CrewManager] CreateCrew Request - Name: " << name << ", LeaderID: " << leaderId << ", Notice: "
              << notice << ", SessionID: " << sessionId << std::endl;

    // 1. PersistenceManager에 작업 위임 (비동기)
    //    메인 스레드는 멈추지 않고 바로 이 함수를 빠져나감.
    PersistenceManager::Instance().CreateCrew(
        name, leaderId, notice, [this, name, leaderId, notice, sessionId, userManager](int32_t newCrewId) {
            // --- 여기가 나중에 실행됨 (Worker Thread) ---

            Protocol::S_CreateCrew res;

            if (newCrewId == -1) {
                std::cout << "[CrewManager] CreateCrew FAILED - Name: " << name << ", LeaderID: " << leaderId
                          << std::endl;

                // 실패 패킷 전송
                res.set_success(false);
                res.set_message("크루 생성에 실패했습니다 (중복된 이름 등).");

                auto session = g_Server->GetSession(sessionId);
                if (session) {
                    session->Send(Protocol::PacketId::S_CREATE_CREW, res);
                }
                return;
            }

            // 2. 메모리에 등록 (동기화 필수)
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto newCrew = std::make_shared<Crew>(newCrewId, name, leaderId);
                newCrew->SetNotice(notice);
                crews_[newCrewId] = newCrew;
                std::cout << "[CrewManager] Crew object created in memory - ID: " << newCrewId << ", Name: " << name
                          << std::endl;
            }

            // 3. User의 crewId 설정 (UserManager는 thread-safe)
            if (userManager) {
                auto user = userManager->FindUser(leaderId);
                if (user) {
                    user->SetCrewId(newCrewId);
                    std::cout << "[CrewManager] Leader's crewId updated - LeaderID: " << leaderId
                              << ", CrewID: " << newCrewId << std::endl;
                } else {
                    std::cout << "[CrewManager] WARNING: Leader user not found in UserManager - LeaderID: " << leaderId
                              << std::endl;
                }
            }

            std::cout << "[CrewManager] Crew Created Successfully - Name: " << name << ", ID: " << newCrewId
                      << ", Leader: " << leaderId << std::endl;

            // 4. 성공 패킷 전송
            res.set_success(true);
            res.set_crew_id(newCrewId);
            res.set_name(name);
            res.set_message("크루가 성공적으로 생성되었습니다.");

            auto session = g_Server->GetSession(sessionId);
            if (session) {
                session->Send(Protocol::PacketId::S_CREATE_CREW, res);
            }
        });
}

bool CrewManager::RemoveCrew(int32_t crewId) {
    std::cout << "[CrewManager] RemoveCrew Request - CrewID: " << crewId << std::endl;

    std::string crewName;
    int memberCount = 0;

    // 1. 메모리에서 제거
    {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = crews_.find(crewId);
        if (it != crews_.end()) {
            crewName = it->second->GetName();
            memberCount = it->second->GetMemberCount();
            crews_.erase(it);
            std::cout << "[CrewManager] Crew removed from memory - ID: " << crewId << ", Name: " << crewName
                      << ", MemberCount: " << memberCount << std::endl;
        } else {
            std::cout << "[CrewManager] RemoveCrew FAILED - Crew not found, ID: " << crewId << std::endl;
            return false;
        }
    }

    // 2. DB에서도 삭제 (비동기)
    PersistenceManager::Instance().DeleteCrew(crewId);
    std::cout << "[CrewManager] DB delete request sent for CrewID: " << crewId << std::endl;

    std::cout << "[CrewManager] Removed Crew Successfully - Name: " << crewName << ", ID: " << crewId << std::endl;
    return true;
}

std::shared_ptr<Crew> CrewManager::GetCrew(int32_t crewId) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = crews_.find(crewId);
    if (it != crews_.end()) {
        std::cout << "[CrewManager] GetCrew SUCCESS - ID: " << crewId << ", Name: " << it->second->GetName()
                  << ", MemberCount: " << it->second->GetMemberCount() << std::endl;
        return it->second;
    }
    std::cout << "[CrewManager] GetCrew FAILED - Crew not found, ID: " << crewId << std::endl;
    return nullptr;
}

std::vector<std::shared_ptr<Crew>> CrewManager::GetAllCrews() {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<std::shared_ptr<Crew>> result;
    result.reserve(crews_.size());

    for (const auto& pair : crews_) {
        result.push_back(pair.second);
    }

    std::cout << "[CrewManager] GetAllCrews - Returning " << result.size() << " crews" << std::endl;
    return result;
}