#pragma once

#include <mysql_connection.h>

#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <shared_mutex>
#include <string>
#include <thread>
#include <vector>

#include "../Utils/Common.h"
#include "PlayerCacheSerializer.h"
#include "RateLimiter.h"
#include "RedisConnectionPool.h"
#include "RedisPubSub.h"

class PersistenceManager {
   public:
    // 싱글톤 인스턴스 접근
    static PersistenceManager& Instance();

    // 초기화 및 종료
    void Initialize(const std::string& dbUrl, const std::string& redisHost);
    void Stop();

    void TryLogin(const std::string& authType, const std::string& authKey,
                  std::function<void(int64_t, std::string, int32_t)> callback);

    void RegisterUser(const std::string& authType, const std::string& authKey, const std::string& username,
                      std::function<void(int64_t)> callback);

    // 1. 유저 데이터 로드 (Redis 캐시 우선, miss 시 DB fallback)
    void LoadPlayer(int64_t userId, std::function<void(bool, PlayerData)> callback);

    // 2. 하드웨어 업그레이드 저장 (Write-Through: Redis + DB)
    void SaveHardwareGrowth(int64_t userId, int cpu, int ram, int network);
    void SaveUserCredits(int64_t userId, int64_t credits);
    void SaveUserDia(int64_t userId, int64_t dia);
    void SaveUserCreditsAndDia(int64_t userId, int64_t credits, int64_t dia);
    void SaveUserCreditsAndTime(int64_t userId, int64_t credits, int64_t lastCpsCalcTime);
    void SaveUserLevelExp(int64_t userId, int32_t level, int64_t exp);

    // 3. 채팅 저장
    void SaveChat(int roomId, int64_t sessionId, const std::string& nick, const std::string& msg);

    // 복사 방지
    PersistenceManager(const PersistenceManager&) = delete;
    void operator=(const PersistenceManager&) = delete;

    void CreateCrew(const std::string& name, uint64_t leaderId, const std::string& notice,
                    std::function<void(int32_t)> callback);

    void DeleteCrew(int32_t crewId, std::function<void(bool)> callback = nullptr);
    void UpdateUserCrewId(uint64_t userId, int32_t crewId);
    void RemoveCrewMember(uint64_t userId);

    // ===== 메가코프 관련 =====
    void SaveMegaCorpEntryTime(int64_t userId, int64_t entryTime);
    void SaveMegaCorpClear(int64_t userId, int32_t clearedId, int32_t nextStageId, double addCreditPerSec);

    // ===== 툴 시스템 =====
    void AddUserTool(int64_t userId, int toolId);
    void RemoveUserTool(int64_t userId, int toolId);
    void SaveEquippedTools(int64_t userId, const std::vector<int>& equippedTools);

    // ===== 일일 던전 =====
    void SaveDailyDungeonClear(int64_t userId, int32_t dungeonType, int32_t newClearCount, const std::string& dateStr);

    // ===== 악명 시스템 =====
    void AddUserSkill(int64_t userId, int skillId);
    void SaveInfamyFormat(int64_t userId, int32_t newInfamyLevel, int64_t newInfamyPoints, int32_t startLevel);
    void SaveInfamyPoints(int64_t userId, int64_t infamyPoints);

    // ===== 크루 기부 =====
    void SaveCrewDonation(int32_t crewId, int32_t crewLevel, int64_t crewExp, int64_t totalDonations);
    void SaveUserTotalDonated(int64_t userId, int64_t totalDonated);

    // ===== 크루 관리 =====
    void SaveCrewNotice(int32_t crewId, const std::string& notice);
    void UpdateUserCrewRole(uint64_t userId, int32_t role);
    void UpdateCrewLeader(int32_t crewId, uint64_t newLeaderUid);

    // ===== 크루 가입 신청 =====
    void AddCrewPendingRequest(int32_t crewId, uint64_t playerUid);
    void RemoveCrewPendingRequest(int32_t crewId, uint64_t playerUid);
    void RemoveAllCrewPendingRequests(int32_t crewId);

    // ===== 업적 시스템 =====
    void SaveAchievement(int64_t userId, int achievementId);
    void SaveCounter(int64_t userId, const std::string& key, int64_t value);

    void UpdateNickname(int64_t userId, const std::string& newNickname, std::function<void(bool)> callback);
    void UpdateProfileIcon(int64_t userId, int32_t newIconId, std::function<void(bool)> callback);

    // 오프라인 보상용 lastLogoutTime 저장
    void SaveLastLogoutTime(int64_t userId, int64_t logoutTime);

    // 캐시 무효화 (외부에서 대규모 리셋 시 호출 가능)
    void InvalidateCache(int64_t userId);

    // 계정 완전 삭제 (DB + Redis + L1 캐시)
    void DeleteAccount(const std::string& authType, const std::string& authKey,
                       std::function<void(bool, int64_t)> callback);

    void LoadUserToCache();

    // RedisClient 접근
    RedisClient& GetRedisClient() {
        return redis_;
    }

    // Rate Limiter 접근
    RateLimiter& GetRateLimiter() {
        return rateLimiter_;
    }

    // Pub/Sub 접근 (채널 핸들러 등록 + 시작)
    RedisPubSub& GetPubSub() {
        return pubSub_;
    }

    // Pub/Sub 시작 (g_Server 초기화 후 호출)
    void StartPubSub();

    // DB 연결 없이 워커 스레드 풀에서 실행 (Redis 전용 비동기 작업 등)
    void PushAsyncTask(std::function<void()> task);

   private:
    PersistenceManager() = default;
    ~PersistenceManager();

    // 내부 작업 큐 관리
    void PushTask(std::function<void(sql::Connection*)> task);
    void WorkerLoop();

    // ===== Redis 캐시 헬퍼 =====
    bool TryLoadFromCache(int64_t userId, PlayerData& outData);
    void WriteToCache(int64_t userId, const PlayerData& data);
    void UpdateCacheFields(int64_t userId, const std::vector<std::pair<std::string, std::string>>& fields);

    static std::string PlayerCacheKey(int64_t userId) {
        return "player:" + std::to_string(userId);
    }

    static constexpr int CACHE_TTL_SECONDS = 1800;  // 30분

   private:
    RedisClient redis_;
    RateLimiter rateLimiter_;
    RedisPubSub pubSub_;
    std::string redisHost_;
    int redisPort_ = 6379;
    bool running_ = false;

    // 워커 스레드 풀
    struct WorkerTask {
        std::function<void(sql::Connection*)> fn;
        bool needsDb;
    };
    std::vector<std::thread> workerThreads_;
    std::queue<WorkerTask> taskQueue_;
    std::mutex queueMutex_;
    std::condition_variable cv_;

    std::shared_mutex loginCacheMutex_;
    std::unordered_map<std::string, LoginCacheEntry> loginCache_;

    std::shared_mutex playerCacheMutex_;
    std::unordered_map<int64_t, PlayerData> playerCache_;
};
