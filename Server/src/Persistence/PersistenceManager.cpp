#include "PersistenceManager.h"

#include <iostream>

#include "DBConnectionPool.h"
#include "DataAccess/LogDAO.h"
#include "DataAccess/UserDAO.h"

PersistenceManager& PersistenceManager::Instance() {
    static PersistenceManager instance;
    return instance;
}

PersistenceManager::~PersistenceManager() {
    Stop();
}

void PersistenceManager::Initialize(const std::string& dbUrl, const std::string& redisHost) {
    // 1. 인프라 초기화
    DBConnectionPool::Instance().Initialize(dbUrl, "root", "MyHardPassword123!@#", 10);

    if (redis_.Connect(redisHost, 6379)) {
        std::cout << "[Persistence] Redis Connected." << std::endl;
    } else {
        std::cerr << "[Persistence] Redis Connection Failed." << std::endl;
    }

    // 2. 워커 스레드 시작
    running_ = true;
    workerThread_ = std::thread(&PersistenceManager::WorkerLoop, this);
    std::cout << "[Persistence] Worker Thread Started." << std::endl;
}

void PersistenceManager::Stop() {
    if (!running_) return;

    running_ = false;
    cv_.notify_all();  // 잠자던 스레드 깨우기

    if (workerThread_.joinable()) {
        workerThread_.join();
    }

    redis_.Disconnect();
    std::cout << "[Persistence] Stopped." << std::endl;
}

void PersistenceManager::TryLogin(const std::string& authType, const std::string& authKey,
                                  std::function<void(int64_t, std::string, int32_t)> callback) {
    PushTask([authType, authKey, callback](sql::Connection* con) {
        // DB에서 ID, 닉네임, crew_id 가져옴
        UserDAO::UserLoginInfo info = UserDAO::FindUserByAuthKey(con, authType, authKey);

        // 결과 전달 (ID, Nickname, CrewID)
        if (callback) callback(info.userId, info.nickname, info.crewId);
    });
}

// [신규] 회원가입 (새 유저 생성)
void PersistenceManager::RegisterUser(const std::string& authType, const std::string& authKey,
                                      const std::string& username, std::function<void(int64_t)> callback) {
    PushTask([authType, authKey, username, callback](sql::Connection* con) {
        // DB 스레드에서 생성 트랜잭션 실행
        int64_t newUserId = UserDAO::CreateUser(con, authType, authKey, username);

        // 생성된 ID 반환 (-1이면 실패)
        if (callback) callback(newUserId);
    });
}

void PersistenceManager::LoadPlayer(int64_t userId, std::function<void(bool, PlayerData)> callback) {
    // *원래는 Redis 조회를 먼저 해야 하지만, 여기선 생략하고 비동기 DB 조회만 구현*
    PushTask([userId, callback](sql::Connection* con) {
        PlayerData data;
        bool success = UserDAO::LoadFullPlayerData(con, userId, data);

        // 주의: 이 콜백은 DB 스레드에서 실행됨.
        // 메인 로직에서 동기화 문제가 없도록 주의하거나, 결과를 다시 메인 큐로 던져야 함.
        if (callback) callback(success, data);
    });
}

void PersistenceManager::SaveHardwareGrowth(int64_t userId, int cpu, int ram, int network) {
    // A. Redis: 즉시 업데이트 (빠른 반응성)
    redis_.Set("user:" + std::to_string(userId) + ":cpu", std::to_string(cpu));

    // B. DB: 비동기 큐에 작업 등록 (느긋하게 저장)
    PushTask([userId, cpu, ram, network](sql::Connection* con) {
        HardwareInfo hw = {cpu, ram, network};
        UserDAO::SaveHardware(con, userId, hw);
    });
}

void PersistenceManager::SaveUserCredits(int64_t userId, int64_t credits) {
    PushTask([userId, credits](sql::Connection* con) { UserDAO::SaveUserCredits(con, userId, credits); });
}

void PersistenceManager::SaveUserCreditsAndTime(int64_t userId, int64_t credits, int64_t lastCpsCalcTime) {
    PushTask([userId, credits, lastCpsCalcTime](sql::Connection* con) {
        UserDAO::SaveUserCreditsAndTime(con, userId, credits, lastCpsCalcTime);
    });
}

void PersistenceManager::SaveUserLevelExp(int64_t userId, int32_t level, int64_t exp) {
    PushTask([userId, level, exp](sql::Connection* con) { UserDAO::SaveUserLevelExp(con, userId, level, exp); });
}

void PersistenceManager::SaveLastLogoutTime(int64_t userId, int64_t logoutTime) {
    PushTask([userId, logoutTime](sql::Connection* con) { UserDAO::SaveLastLogoutTime(con, userId, logoutTime); });
}

void PersistenceManager::SaveChat(int roomId, int64_t sessionId, const std::string& nick, const std::string& msg) {
    // A. Redis: 채팅방별 메시지 리스트 갱신
    std::string redisKey = "room:chat:" + std::to_string(roomId);
    redis_.LPush(redisKey, nick + ":" + msg);

    // B. DB: 로그 영구 저장 (비동기)
    PushTask([roomId, sessionId, nick, msg](sql::Connection* con) {
        // ChataLog 구조체 (sessionId, roomId, nicknme, message, timestamp)
        // timestamp는 0으로 넣으면 DB 쿼리의 FROM_UNIXTIME(?) 부분이나 NOW() 처리에 따라 달라질 수 있음
        ChatLog log = {sessionId, roomId, nick, msg, 0};
        LogDAO::InsertChatLog(con, log);
    });
}

void PersistenceManager::PushTask(std::function<void(sql::Connection*)> task) {
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        taskQueue_.push(std::move(task));
    }
    cv_.notify_one();
}

void PersistenceManager::CreateCrew(const std::string& name, uint64_t leaderId, const std::string& notice,
                                    std::function<void(int32_t)> callback) {
    // 작업 큐에 람다 함수(Task)를 넣습니다.
    PushTask([name, leaderId, notice, callback](sql::Connection* con) {
        // 1. UserDAO 호출 (커넥션을 인자로 전달)
        // 주의: UserDAO::CreateCrew는 (sql::Connection*, name, leaderId, notice) 형태여야 함
        int32_t newCrewId = UserDAO::CreateCrew(con, name, leaderId, notice);

        // 2. 결과 콜백 실행
        // 주의: 이 콜백은 'Worker Thread'에서 실행됩니다.
        // CrewManager에서 받을 때 Lock 처리가 필요할 수 있습니다.
        if (callback) {
            callback(newCrewId);
        }
    });
}

void PersistenceManager::DeleteCrew(int32_t crewId, std::function<void(bool)> callback) {
    PushTask([crewId, callback](sql::Connection* con) {
        bool success = UserDAO::DeleteCrew(con, crewId);
        if (callback) {
            callback(success);
        }
    });
}

void PersistenceManager::UpdateUserCrewId(uint64_t userId, int32_t crewId) {
    PushTask([userId, crewId](sql::Connection* con) { UserDAO::UpdateUserCrewId(con, userId, crewId); });
}

void PersistenceManager::RemoveCrewMember(uint64_t userId) {
    PushTask([userId](sql::Connection* con) { UserDAO::RemoveCrewMember(con, userId); });
}

// =============================================================
// 메가코프 관련
// =============================================================

void PersistenceManager::SaveMegaCorpEntryTime(int64_t userId, int64_t entryTime) {
    PushTask([userId, entryTime](sql::Connection* con) { UserDAO::UpdateMegaCorpEntryTime(con, userId, entryTime); });
}

void PersistenceManager::SaveMegaCorpClear(int64_t userId, int32_t clearedId, int32_t nextStageId,
                                           double addCreditPerSec) {
    PushTask([userId, clearedId, nextStageId, addCreditPerSec](sql::Connection* con) {
        UserDAO::UpdateMegaCorpClear(con, userId, clearedId, nextStageId, addCreditPerSec);
    });
}

// =============================================================
// 툴 시스템
// =============================================================

void PersistenceManager::AddUserTool(int64_t userId, int toolId) {
    PushTask([userId, toolId](sql::Connection* con) { UserDAO::AddUserTool(con, userId, toolId); });
}

void PersistenceManager::RemoveUserTool(int64_t userId, int toolId) {
    PushTask([userId, toolId](sql::Connection* con) { UserDAO::RemoveUserTool(con, userId, toolId); });
}

void PersistenceManager::SaveEquippedTools(int64_t userId, const std::vector<int>& equippedTools) {
    PushTask([userId, equippedTools](sql::Connection* con) { UserDAO::SaveEquippedTools(con, userId, equippedTools); });
}

// =============================================================
// 일일 던전
// =============================================================

void PersistenceManager::SaveDailyDungeonClear(int64_t userId, int32_t dungeonType, int32_t newClearCount,
                                               const std::string& dateStr) {
    PushTask([userId, dungeonType, newClearCount, dateStr](sql::Connection* con) {
        UserDAO::SaveDailyDungeonClear(con, userId, dungeonType, newClearCount, dateStr);
    });
}

// =============================================================
// 악명 시스템
// =============================================================

void PersistenceManager::AddUserSkill(int64_t userId, int skillId) {
    PushTask([userId, skillId](sql::Connection* con) { UserDAO::AddUserSkill(con, userId, skillId); });
}

void PersistenceManager::SaveInfamyFormat(int64_t userId, int32_t newInfamyLevel, int64_t newInfamyPoints,
                                          int32_t startLevel) {
    PushTask([userId, newInfamyLevel, newInfamyPoints, startLevel](sql::Connection* con) {
        UserDAO::SaveInfamyFormat(con, userId, newInfamyLevel, newInfamyPoints, startLevel);
    });
}

void PersistenceManager::SaveInfamyPoints(int64_t userId, int64_t infamyPoints) {
    PushTask([userId, infamyPoints](sql::Connection* con) {
        try {
            std::unique_ptr<sql::PreparedStatement> pstmt(
                con->prepareStatement("UPDATE users SET infamy_points = ? WHERE id = ?"));
            pstmt->setInt64(1, infamyPoints);
            pstmt->setInt64(2, userId);
            pstmt->executeUpdate();
        } catch (sql::SQLException& e) {
            std::cerr << "[Persistence] SaveInfamyPoints Error: " << e.what() << std::endl;
        }
    });
}

// =============================================================
// 크루 기부
// =============================================================

void PersistenceManager::SaveCrewDonation(int32_t crewId, int32_t crewLevel, int64_t crewExp, int64_t totalDonations) {
    PushTask([crewId, crewLevel, crewExp, totalDonations](sql::Connection* con) {
        UserDAO::SaveCrewDonation(con, crewId, crewLevel, crewExp, totalDonations);
    });
}

void PersistenceManager::SaveUserTotalDonated(int64_t userId, int64_t totalDonated) {
    PushTask(
        [userId, totalDonated](sql::Connection* con) { UserDAO::SaveUserTotalDonated(con, userId, totalDonated); });
}

// =============================================================
// 크루 관리
// =============================================================

void PersistenceManager::SaveCrewNotice(int32_t crewId, const std::string& notice) {
    PushTask([crewId, notice](sql::Connection* con) { UserDAO::SaveCrewNotice(con, crewId, notice); });
}

void PersistenceManager::UpdateUserCrewRole(uint64_t userId, int32_t role) {
    PushTask([userId, role](sql::Connection* con) { UserDAO::UpdateUserCrewRole(con, userId, role); });
}

// =============================================================
// 업적 시스템
// =============================================================

void PersistenceManager::SaveAchievement(int64_t userId, int achievementId) {
    PushTask(
        [userId, achievementId](sql::Connection* con) { UserDAO::SaveUserAchievement(con, userId, achievementId); });
}

void PersistenceManager::SaveCounter(int64_t userId, const std::string& key, int64_t value) {
    PushTask([userId, key, value](sql::Connection* con) { UserDAO::SaveUserCounter(con, userId, key, value); });
}

void PersistenceManager::UpdateNickname(int64_t userId, const std::string& newNickname,
                                        std::function<void(bool)> callback) {
    PushTask([this, userId, newNickname, callback](sql::Connection* con) {
        bool success = UserDAO::UpdateNickname(con, userId, newNickname);

        if (callback) callback(success);
    });
}

void PersistenceManager::WorkerLoop() {
    while (running_) {
        std::function<void(sql::Connection*)> task;
        {
            std::unique_lock<std::mutex> lock(queueMutex_);

            // 대기 진입 로그
            // std::cout << "DEBUG: [WorkerLoop] 작업 대기 중..." << std::endl;

            cv_.wait(lock, [this] { return !taskQueue_.empty() || !running_; });

            if (!running_ && taskQueue_.empty()) {
                break;
            }

            if (!taskQueue_.empty()) {
                task = std::move(taskQueue_.front());
                taskQueue_.pop();
            }
        }

        if (task) {
            sql::Connection* con = DBConnectionPool::Instance().Borrow();
            if (con) {
                try {
                    task(con);
                } catch (std::exception& e) {
                    std::cerr << "ERROR: [Persistence] DB Task Error: " << e.what() << std::endl;
                }
                DBConnectionPool::Instance().Return(con);
            } else {
                std::cerr << "ERROR: [Persistence] 커넥션 대여 실패! (NULL 반환됨)" << std::endl;
            }
        }
    }
}