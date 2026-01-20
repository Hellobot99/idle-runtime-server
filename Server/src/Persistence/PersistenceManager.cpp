#include "PersistenceManager.h"
#include "DBConnectionPool.h"
#include "DataAccess/UserDAO.h"
#include "DataAccess/LogDAO.h"
#include <iostream>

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
    cv_.notify_all(); // 잠자던 스레드 깨우기

    if (workerThread_.joinable()) {
        workerThread_.join();
    }
    
    redis_.Disconnect();
    std::cout << "[Persistence] Stopped." << std::endl;
}

void PersistenceManager::TryLogin(const std::string& authType, const std::string& authKey, std::function<void(int64_t, std::string)> callback) {
    PushTask([authType, authKey, callback](sql::Connection* con) {
        // DB에서 ID와 닉네임 둘 다 가져옴
        std::pair<int64_t, std::string> result = UserDAO::FindUserByAuthKey(con, authType, authKey);
        
        // 결과 전달 (ID, Nickname)
        if (callback) callback(result.first, result.second);
    });
}

// [신규] 회원가입 (새 유저 생성)
void PersistenceManager::RegisterUser(const std::string& authType, const std::string& authKey, const std::string& username, std::function<void(int64_t)> callback) {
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

void PersistenceManager::SaveHardwareGrowth(int64_t userId, int cpu, int ram) {
    // A. Redis: 즉시 업데이트 (빠른 반응성)
    redis_.Set("user:" + std::to_string(userId) + ":cpu", std::to_string(cpu));

    // B. DB: 비동기 큐에 작업 등록 (느긋하게 저장)
    PushTask([userId, cpu, ram](sql::Connection* con) {
        HardwareInfo hw = {cpu, ram, 0};
        UserDAO::SaveHardware(con, userId, hw);
    });
}

void PersistenceManager::SaveChat(int roomId, int64_t sessionId, const std::string& nick, const std::string& msg) {
    // A. Redis: 채팅방별 메시지 리스트 갱신
    std::cout<<"Save Chat"<<std::endl;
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

void PersistenceManager::WorkerLoop() {
    std::cout << "DEBUG: [WorkerLoop] 스레드 루프 시작!" << std::endl;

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
            std::cout << "DEBUG: [WorkerLoop] DB 커넥션 대여 시도..." << std::endl;
            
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