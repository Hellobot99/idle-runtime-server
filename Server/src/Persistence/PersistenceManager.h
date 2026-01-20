#pragma once

#include "RedisClient.h"
#include "../Utils/Common.h"
#include <mysql_connection.h>

#include <string>
#include <functional>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>

class PersistenceManager {
public:
    // 싱글톤 인스턴스 접근
    static PersistenceManager& Instance();

    // 초기화 및 종료
    void Initialize(const std::string& dbUrl, const std::string& redisHost);
    void Stop();

    void TryLogin(const std::string& authType, const std::string& authKey, std::function<void(int64_t, std::string)> callback);

    void RegisterUser(const std::string& authType, const std::string& authKey, const std::string& username, std::function<void(int64_t)> callback);

    // 1. 유저 데이터 로드
    void LoadPlayer(int64_t userId, std::function<void(bool, PlayerData)> callback);

    // 2. 하드웨어 업그레이드 저장 (Write-Back)
    void SaveHardwareGrowth(int64_t userId, int cpu, int ram);

    // 3. 채팅 저장
    void SaveChat(int roomId, int64_t sessionId, const std::string& nick, const std::string& msg);

    // 복사 방지
    PersistenceManager(const PersistenceManager&) = delete;
    void operator=(const PersistenceManager&) = delete;

private:
    PersistenceManager() = default;
    ~PersistenceManager();

    // 내부 작업 큐 관리
    void PushTask(std::function<void(sql::Connection*)> task);
    void WorkerLoop();

private:
    RedisClient redis_;
    bool running_ = false;

    // 워커 스레드 관련
    std::thread workerThread_;
    std::queue<std::function<void(sql::Connection*)>> taskQueue_;
    std::mutex queueMutex_;
    std::condition_variable cv_;
};