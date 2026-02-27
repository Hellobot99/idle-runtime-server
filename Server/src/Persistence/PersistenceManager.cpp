#include "PersistenceManager.h"

#include <algorithm>
#include <iostream>

#include "../Gen/Protocol.pb.h"
#include "../Network/Server.h"
#include "Auth/GoogleAuthHelper.h"
#include "Config/ConfigManager.h"
#include "DBConnectionPool.h"
#include "DataAccess/LogDAO.h"
#include "DataAccess/UserDAO.h"

extern Server* g_Server;

PersistenceManager& PersistenceManager::Instance() {
    static PersistenceManager instance;
    return instance;
}

PersistenceManager::~PersistenceManager() {
    Stop();
}

void PersistenceManager::Initialize(const std::string& dbUrl, const std::string& redisHost) {
    auto& config = ConfigManager::Instance();

    // DB 연결 (config에서 user, password, pool_size 읽기)
    DBConnectionPool::Instance().Initialize(dbUrl, config.GetDBUser(), config.GetDBPassword(), config.GetDBPoolSize());

    // Redis 연결 (config에서 port 읽기)
    redisHost_ = config.GetRedisHost();
    redisPort_ = config.GetRedisPort();
    RedisConnectionPool::Instance().Initialize(redisHost_, redisPort_, config.GetRedisPoolSize());
    rateLimiter_.Initialize(&redis_);

    running_ = true;
    int workerCount = config.GetDBPoolSize();
    if (workerCount < 1) workerCount = 1;
    if (workerCount > 20) workerCount = 20;
    workerThreads_.reserve(workerCount);
    for (int i = 0; i < workerCount; ++i) {
        workerThreads_.emplace_back(&PersistenceManager::WorkerLoop, this);
    }
    std::cout << "[Persistence] Worker Thread Pool Started (" << workerCount << " threads)." << std::endl;

    LoadUserToCache();
}

void PersistenceManager::StartPubSub() {
    // 채널 핸들러 등록
    pubSub_.Subscribe("global:notice", [](const std::string& /*channel*/, const std::string& message) {
        if (!g_Server) return;

        Protocol::S_Notice pkt;
        pkt.set_notice_text(message);
        pkt.set_notice_type(0);
        g_Server->Broadcast(Protocol::PacketId::S_NOTICE, pkt);

        std::cout << "[PubSub] Global Notice: " << message << std::endl;
    });

    pubSub_.Subscribe("global:maintenance", [](const std::string& /*channel*/, const std::string& message) {
        if (!g_Server) return;

        Protocol::S_Notice pkt;
        pkt.set_notice_text("[Maintenance] " + message);
        pkt.set_notice_type(3);  // 3 = Maintenance Notice
        g_Server->Broadcast(Protocol::PacketId::S_NOTICE, pkt);

        std::cout << "[PubSub] Maintenance: " << message << std::endl;
    });

    pubSub_.Subscribe("global:chat", [](const std::string& /*channel*/, const std::string& message) {
        if (!g_Server) return;

        // 메시지 형식: "nickname|content"
        auto sep = message.find('|');
        if (sep == std::string::npos) return;

        std::string nick = message.substr(0, sep);
        std::string content = message.substr(sep + 1);

        Protocol::S_Chat pkt;
        pkt.set_nickname("[Global] " + nick);
        pkt.set_message(content);
        pkt.set_type(Protocol::CHAT_TYPE_GLOBAL);
        g_Server->Broadcast(Protocol::PacketId::S_CHAT, pkt);
    });

    // 구독 전용 Redis 연결 시작 + 리스너 스레드
    if (!pubSub_.Start(redisHost_, redisPort_)) {
        std::cerr << "[Persistence] PubSub Start Failed." << std::endl;
    }
}

void PersistenceManager::Stop() {
    if (!running_) return;

    running_ = false;
    cv_.notify_all();

    pubSub_.Stop();

    for (auto& t : workerThreads_) {
        if (t.joinable()) t.join();
    }
    workerThreads_.clear();

    std::cout << "[Persistence] Stopped." << std::endl;
}

// =============================================================
// Redis 캐시 헬퍼
// =============================================================

bool PersistenceManager::TryLoadFromCache(int64_t userId, PlayerData& outData) {
    auto fields = redis_.HGetAll(PlayerCacheKey(userId));
    if (fields.empty()) return false;

    return PlayerCacheSerializer::Deserialize(fields, userId, outData);
}

void PersistenceManager::WriteToCache(int64_t userId, const PlayerData& data) {
    {
        std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
        playerCache_[userId] = data;
    }

    if (!redis_.IsConnected()) return;

    auto fields = PlayerCacheSerializer::Serialize(data);
    std::vector<std::pair<std::string, std::string>> fieldVec(fields.begin(), fields.end());

    std::string key = PlayerCacheKey(userId);
    redis_.HMSet(key, fieldVec);
    redis_.Expire(key, CACHE_TTL_SECONDS);
}

void PersistenceManager::UpdateCacheFields(int64_t userId,
                                           const std::vector<std::pair<std::string, std::string>>& fields) {
    if (!redis_.IsConnected()) return;

    {
        std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
        auto it = playerCache_.find(userId);
        if (it != playerCache_.end()) {
            auto& data = it->second;
            for (const auto& [field, value] : fields) {
                // 기본 정보
                if (field == "nickname")
                    data.nickname = value;
                else if (field == "credits")
                    data.credits = std::stoll(value);
                else if (field == "dia")
                    data.dia = std::stoll(value);
                else if (field == "level")
                    data.level = std::stoi(value);
                else if (field == "exp")
                    data.exp = std::stoll(value);
                else if (field == "lastCpsCalcTime")
                    data.lastCpsCalcTime = std::stoll(value);
                else if (field == "lastLogoutTime")
                    data.lastLogoutTime = std::stoll(value);
                // 하드웨어
                else if (field == "cpuLevel")
                    data.hardware.cpuLevel = std::stoi(value);
                else if (field == "ramLevel")
                    data.hardware.ramLevel = std::stoi(value);
                else if (field == "networkLevel")
                    data.hardware.networkLevel = std::stoi(value);
                // 악명
                else if (field == "infamyLevel")
                    data.infamyLevel = std::stoi(value);
                else if (field == "infamyPoints")
                    data.infamyPoints = std::stoll(value);
                // 메가코프
                else if (field == "mc_currentStageId")
                    data.megaCorp.currentStageId = std::stoi(value);
                else if (field == "mc_maxClearedId")
                    data.megaCorp.maxClearedId = std::stoi(value);
                else if (field == "mc_entryTime")
                    data.megaCorp.entryTime = std::stoll(value);
                else if (field == "mc_totalCreditPerSec")
                    data.megaCorp.totalCreditPerSec = std::stod(value);
                else if (field == "mc_lastRewardTime")
                    data.megaCorp.lastRewardTime = std::stoll(value);
                // 일일 던전
                else if (field == "dd_creditClears")
                    data.dailyDungeon.creditClearCount = std::stoi(value);
                else if (field == "dd_toolClears")
                    data.dailyDungeon.toolClearCount = std::stoi(value);
                else if (field == "dd_lastDate")
                    data.dailyDungeon.lastClearDate = value;
                // 컬렉션
                else if (field == "skills")
                    data.skills = PlayerCacheSerializer::DeserializeIntVec(value);
                else if (field == "ownedTools")
                    data.ownedTools = PlayerCacheSerializer::DeserializeIntVec(value);
                else if (field == "equippedTools")
                    data.equippedTools = PlayerCacheSerializer::DeserializeIntVec(value);
                else if (field == "completedAchievements")
                    data.completedAchievements = PlayerCacheSerializer::DeserializeIntVec(value);
                // 크루
                else if (field == "crewId")
                    data.crewId = std::stoi(value);
                // 카운터
                else if (field == "counters")
                    data.counters = PlayerCacheSerializer::DeserializeCounters(value);
            }
        }
    }

    // Redis L2 업데이트: 로직 스레드 블로킹 방지를 위해 비동기 처리
    std::string key = PlayerCacheKey(userId);
    auto capturedFields = fields;
    PushAsyncTask([this, key, capturedFields = std::move(capturedFields)]() {
        for (const auto& [field, value] : capturedFields) {
            redis_.HSet(key, field, value);
        }
    });
}

void PersistenceManager::InvalidateCache(int64_t userId) {
    if (!redis_.IsConnected()) return;

    {
        std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
        playerCache_.erase(userId);
    }

    redis_.Del(PlayerCacheKey(userId));
}

void PersistenceManager::DeleteAccount(const std::string& authType, const std::string& authKey,
                                       std::function<void(bool, int64_t)> callback) {
    PushTask([this, authType, authKey, callback](sql::Connection* con) {
        int64_t userId = 0;
        bool ok = UserDAO::DeleteUserByAuthKey(con, authType, authKey, userId);

        if (ok && userId > 0) {
            // L1 캐시 제거
            {
                std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
                playerCache_.erase(userId);
            }
            {
                std::unique_lock<std::shared_mutex> lock(loginCacheMutex_);
                loginCache_.erase("login:" + authType + ":" + authKey);
            }

            // Redis 캐시 제거
            if (redis_.IsConnected()) {
                redis_.Del(PlayerCacheKey(userId));
                redis_.Del("login:" + authType + ":" + authKey);
            }
        }

        if (callback) callback(ok, userId);
    });
}

// =============================================================
// 인증
// =============================================================

void PersistenceManager::TryLogin(const std::string& authType, const std::string& authKey,
                                  std::function<void(int64_t, std::string, int32_t)> callback) {
    std::string key = "login:" + authType + ":" + authKey;

    {
        std::shared_lock<std::shared_mutex> lock(loginCacheMutex_);
        auto it = loginCache_.find(key);
        if (it != loginCache_.end()) {
            callback(it->second.userId, it->second.nickname, it->second.crewId);
            return;
        }
    }

    auto cached = redis_.HGetAll(key);

    if (!cached.empty()) {
        // Redis 캐시 히트
        callback(std::stoll(cached["userId"]), cached["nickname"], std::stoi(cached["crewId"]));

        {
            std::unique_lock<std::shared_mutex> lock(loginCacheMutex_);
            loginCache_[key] = {std::stoll(cached["userId"]), cached["nickname"], std::stoi(cached["crewId"])};
        }

        return;
    }

    PushTask([this, authType, authKey, callback](sql::Connection* con) {
        std::string resolvedKey = authKey;

        // Google 로그인: id_token → Google API 검증 → sub(유저 고유 ID)로 변환
        if (authType == "GOOGLE") {
            auto tokenInfo = GoogleAuthHelper::VerifyIdToken(authKey);
            if (!tokenInfo.valid) {
                if (callback) callback(-1, "", 0);
                return;
            }
            resolvedKey = tokenInfo.sub;
        }

        UserDAO::UserLoginInfo info = UserDAO::FindUserByAuthKey(con, authType, resolvedKey);
        if (callback) callback(info.userId, info.nickname, info.crewId);

        std::string key = "login:" + authType + ":" + authKey;

        if (info.userId != -1) {
            redis_.HMSet(key, {{"userId", std::to_string(info.userId)},
                               {"nickname", info.nickname},
                               {"crewId", std::to_string(info.crewId)}});

            {
                std::unique_lock<std::shared_mutex> lock(loginCacheMutex_);
                loginCache_[key] = {info.userId, info.nickname, info.crewId};
            }
        }
    });
}

void PersistenceManager::RegisterUser(const std::string& authType, const std::string& authKey,
                                      const std::string& username, std::function<void(int64_t)> callback) {
    int count = Utf8Length(username);
    if (count < 2 || count > 20) {
        if (callback) callback(-2);
        return;
    }

    PushTask([this, authType, authKey, username, callback](sql::Connection* con) {
        std::string resolvedKey = authKey;

        // Google 가입: id_token → sub로 변환하여 저장
        if (authType == "GOOGLE") {
            auto tokenInfo = GoogleAuthHelper::VerifyIdToken(authKey);
            if (!tokenInfo.valid) {
                if (callback) callback(-1);
                return;
            }
            resolvedKey = tokenInfo.sub;
        }

        int64_t newUserId = UserDAO::CreateUser(con, authType, resolvedKey, username);
        if (callback) callback(newUserId);

        if (newUserId != -1) {
            std::string key = "login:" + authType + ":" + authKey;
            redis_.HMSet(
                key, {{"userId", std::to_string(newUserId)}, {"nickname", username}, {"crewId", std::to_string(0)}});

            {
                std::unique_lock<std::shared_mutex> lock(loginCacheMutex_);
                loginCache_[key] = {newUserId, username, 0};
            }
        }
    });
}

// =============================================================
// 유저 데이터 로드 (Redis 캐시 우선)
// =============================================================

void PersistenceManager::LoadPlayer(int64_t userId, std::function<void(bool, PlayerData)> callback) {
    {
        std::shared_lock<std::shared_mutex> lock(playerCacheMutex_);
        auto it = playerCache_.find(userId);
        if (it != playerCache_.end()) {
            callback(true, it->second);
            return;
        }
    }

    // 2. Redis 캐시 확인 (즉시 반환)
    PlayerData cachedData;
    if (TryLoadFromCache(userId, cachedData)) {
        {
            std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
            playerCache_[userId] = cachedData;
        }
        if (callback) callback(true, cachedData);
        return;
    }

    // 3. Cache miss → DB에서 로드
    PushTask([this, userId, callback](sql::Connection* con) {
        PlayerData data;
        bool success = UserDAO::LoadFullPlayerData(con, userId, data);

        if (success) {
            WriteToCache(userId, data);
        }

        if (callback) callback(success, data);
    });
}

void PersistenceManager::LoadUserToCache() {
    PushTask([this](sql::Connection* con) {
        auto info = UserDAO::LoadAllUserAuth(con);
        for (auto& u : info) {
            // 로그인 캐시
            std::string key = "login:" + u.authType + ":" + u.authKey;
            redis_.HMSet(
                key,
                {{"userId", std::to_string(u.userId)}, {"nickname", u.nickname}, {"crewId", std::to_string(u.crewId)}});

            // PlayerData 캐시
            PlayerData data;
            if (UserDAO::LoadFullPlayerData(con, u.userId, data)) {
                WriteToCache(u.userId, data);
            }
            {
                std::unique_lock<std::shared_mutex> lock(loginCacheMutex_);

                LoginCacheEntry loginCacheEntry_ = {u.userId, u.nickname, u.crewId};
                loginCache_[key] = loginCacheEntry_;
            }
        }
        std::cout << "[Cache] Load complete! (" << info.size() << " users)" << std::endl;
    });
}

// =============================================================
// Save: 하드웨어
// =============================================================

void PersistenceManager::SaveHardwareGrowth(int64_t userId, int cpu, int ram, int network) {
    UpdateCacheFields(userId, {{"cpuLevel", std::to_string(cpu)},
                               {"ramLevel", std::to_string(ram)},
                               {"networkLevel", std::to_string(network)}});

    PushTask([userId, cpu, ram, network](sql::Connection* con) {
        HardwareInfo hw = {cpu, ram, network};
        UserDAO::SaveHardware(con, userId, hw);
    });
}

// =============================================================
// Save: 재화/경험치
// =============================================================

void PersistenceManager::SaveUserCredits(int64_t userId, int64_t credits) {
    UpdateCacheFields(userId, {{"credits", std::to_string(credits)}});

    PushTask([userId, credits](sql::Connection* con) { UserDAO::SaveUserCredits(con, userId, credits); });
}

void PersistenceManager::SaveUserCreditsAndTime(int64_t userId, int64_t credits, int64_t lastCpsCalcTime) {
    UpdateCacheFields(userId,
                      {{"credits", std::to_string(credits)}, {"lastCpsCalcTime", std::to_string(lastCpsCalcTime)}});

    PushTask([userId, credits, lastCpsCalcTime](sql::Connection* con) {
        UserDAO::SaveUserCreditsAndTime(con, userId, credits, lastCpsCalcTime);
    });
}

void PersistenceManager::SaveUserDia(int64_t userId, int64_t dia) {
    UpdateCacheFields(userId, {{"dia", std::to_string(dia)}});
    PushTask([userId, dia](sql::Connection* con) { UserDAO::SaveUserDia(con, userId, dia); });
}

void PersistenceManager::SaveUserCreditsAndDia(int64_t userId, int64_t credits, int64_t dia) {
    UpdateCacheFields(userId, {{"credits", std::to_string(credits)}, {"dia", std::to_string(dia)}});
    PushTask([userId, credits, dia](sql::Connection* con) {
        UserDAO::SaveUserCredits(con, userId, credits);
        UserDAO::SaveUserDia(con, userId, dia);
    });
}

void PersistenceManager::SaveUserLevelExp(int64_t userId, int32_t level, int64_t exp) {
    UpdateCacheFields(userId, {{"level", std::to_string(level)}, {"exp", std::to_string(exp)}});

    PushTask([userId, level, exp](sql::Connection* con) { UserDAO::SaveUserLevelExp(con, userId, level, exp); });
}

// =============================================================
// Save: 오프라인 보상용 로그아웃 시간
// =============================================================

void PersistenceManager::SaveLastLogoutTime(int64_t userId, int64_t logoutTime) {
    UpdateCacheFields(userId, {{"lastLogoutTime", std::to_string(logoutTime)}});
    if (redis_.IsConnected()) {
        redis_.Expire(PlayerCacheKey(userId), CACHE_TTL_SECONDS);
    }

    PushTask([userId, logoutTime](sql::Connection* con) { UserDAO::SaveLastLogoutTime(con, userId, logoutTime); });
}

// =============================================================
// 채팅 저장
// =============================================================

void PersistenceManager::SaveChat(int roomId, int64_t sessionId, const std::string& nick, const std::string& msg) {
    std::string redisKey = "room:chat:" + std::to_string(roomId);
    redis_.LPush(redisKey, nick + ":" + msg);

    PushTask([roomId, sessionId, nick, msg](sql::Connection* con) {
        ChatLog log = {sessionId, roomId, nick, msg, 0};
        LogDAO::InsertChatLog(con, log);
    });
}

// =============================================================
// 크루 관련
// =============================================================

void PersistenceManager::CreateCrew(const std::string& name, uint64_t leaderId, const std::string& notice,
                                    std::function<void(int32_t)> callback) {
    PushTask([name, leaderId, notice, callback](sql::Connection* con) {
        int32_t newCrewId = UserDAO::CreateCrew(con, name, leaderId, notice);
        if (callback) callback(newCrewId);
    });
}

void PersistenceManager::DeleteCrew(int32_t crewId, std::function<void(bool)> callback) {
    PushTask([crewId, callback](sql::Connection* con) {
        bool success = UserDAO::DeleteCrew(con, crewId);
        if (callback) callback(success);
    });
}

void PersistenceManager::UpdateUserCrewId(uint64_t userId, int32_t crewId) {
    UpdateCacheFields(userId, {{"crewId", std::to_string(crewId)}});
    PushTask([userId, crewId](sql::Connection* con) { UserDAO::UpdateUserCrewId(con, userId, crewId); });
}

void PersistenceManager::RemoveCrewMember(uint64_t userId) {
    UpdateCacheFields(userId, {{"crewId", "0"}});
    PushTask([userId](sql::Connection* con) { UserDAO::RemoveCrewMember(con, userId); });
}

// =============================================================
// 메가코프 관련
// =============================================================

void PersistenceManager::SaveMegaCorpEntryTime(int64_t userId, int64_t entryTime) {
    UpdateCacheFields(userId, {{"mc_entryTime", std::to_string(entryTime)}});

    PushTask([userId, entryTime](sql::Connection* con) { UserDAO::UpdateMegaCorpEntryTime(con, userId, entryTime); });
}

void PersistenceManager::SaveMegaCorpClear(int64_t userId, int32_t clearedId, int32_t nextStageId,
                                           double addCreditPerSec) {
    UpdateCacheFields(
        userId, {{"mc_maxClearedId", std::to_string(clearedId)}, {"mc_currentStageId", std::to_string(nextStageId)}});

    PushTask([userId, clearedId, nextStageId, addCreditPerSec](sql::Connection* con) {
        UserDAO::UpdateMegaCorpClear(con, userId, clearedId, nextStageId, addCreditPerSec);
    });
}

// =============================================================
// 툴 시스템
// =============================================================

void PersistenceManager::AddUserTool(int64_t userId, int toolId) {
    if (redis_.IsConnected()) {
        {
            std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
            auto it = playerCache_.find(userId);
            if (it != playerCache_.end()) {
                it->second.ownedTools.push_back(toolId);
            }
        }

        std::string key = PlayerCacheKey(userId);
        auto fields = redis_.HGetAll(key);
        if (!fields.empty() && fields.count("_v")) {
            std::string current = fields.count("ownedTools") ? fields["ownedTools"] : "";
            if (!current.empty()) current += ",";
            current += std::to_string(toolId);
            redis_.HSet(key, "ownedTools", current);
        }
    }

    PushTask([userId, toolId](sql::Connection* con) { UserDAO::AddUserTool(con, userId, toolId); });
}

void PersistenceManager::RemoveUserTool(int64_t userId, int toolId) {
    if (redis_.IsConnected()) {
        {
            std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
            auto it = playerCache_.find(userId);
            if (it != playerCache_.end()) {
                auto iter = std::find(it->second.ownedTools.begin(), it->second.ownedTools.end(), toolId);
                if (iter != it->second.ownedTools.end()) it->second.ownedTools.erase(iter);

                auto iter2 = std::find(it->second.equippedTools.begin(), it->second.equippedTools.end(), toolId);
                if (iter2 != it->second.equippedTools.end()) it->second.equippedTools.erase(iter2);
            }
        }

        std::string key = PlayerCacheKey(userId);
        auto fields = redis_.HGetAll(key);
        if (!fields.empty() && fields.count("_v")) {
            auto tools =
                PlayerCacheSerializer::DeserializeIntVec(fields.count("ownedTools") ? fields["ownedTools"] : "");
            tools.erase(std::remove(tools.begin(), tools.end(), toolId), tools.end());
            redis_.HSet(key, "ownedTools", PlayerCacheSerializer::SerializeIntVec(tools));

            auto equipped =
                PlayerCacheSerializer::DeserializeIntVec(fields.count("equippedTools") ? fields["equippedTools"] : "");
            equipped.erase(std::remove(equipped.begin(), equipped.end(), toolId), equipped.end());
            redis_.HSet(key, "equippedTools", PlayerCacheSerializer::SerializeIntVec(equipped));
        }
    }

    PushTask([userId, toolId](sql::Connection* con) { UserDAO::RemoveUserTool(con, userId, toolId); });
}

void PersistenceManager::SaveEquippedTools(int64_t userId, const std::vector<int>& equippedTools) {
    UpdateCacheFields(userId, {{"equippedTools", PlayerCacheSerializer::SerializeIntVec(equippedTools)}});

    PushTask([userId, equippedTools](sql::Connection* con) { UserDAO::SaveEquippedTools(con, userId, equippedTools); });
}

// =============================================================
// 일일 던전
// =============================================================

void PersistenceManager::SaveDailyDungeonClear(int64_t userId, int32_t dungeonType, int32_t newClearCount,
                                               const std::string& dateStr) {
    std::string field = (dungeonType == 1) ? "dd_creditClears" : "dd_toolClears";
    UpdateCacheFields(userId, {{field, std::to_string(newClearCount)}, {"dd_lastDate", dateStr}});

    PushTask([userId, dungeonType, newClearCount, dateStr](sql::Connection* con) {
        UserDAO::SaveDailyDungeonClear(con, userId, dungeonType, newClearCount, dateStr);
    });
}

// =============================================================
// 악명 시스템
// =============================================================

void PersistenceManager::AddUserSkill(int64_t userId, int skillId) {
    if (redis_.IsConnected()) {
        {
            std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
            auto it = playerCache_.find(userId);
            if (it != playerCache_.end()) {
                it->second.skills.push_back(skillId);
            }
        }

        std::string key = PlayerCacheKey(userId);
        auto fields = redis_.HGetAll(key);
        if (!fields.empty() && fields.count("_v")) {
            std::string current = fields.count("skills") ? fields["skills"] : "";
            if (!current.empty()) current += ",";
            current += std::to_string(skillId);
            redis_.HSet(key, "skills", current);
        }
    }

    PushTask([userId, skillId](sql::Connection* con) { UserDAO::AddUserSkill(con, userId, skillId); });
}

void PersistenceManager::SaveInfamyFormat(int64_t userId, int32_t newInfamyLevel, int64_t newInfamyPoints,
                                          int32_t startLevel) {
    // 신분 세탁: 대규모 리셋이므로 캐시 전체 무효화
    InvalidateCache(userId);

    PushTask([userId, newInfamyLevel, newInfamyPoints, startLevel](sql::Connection* con) {
        UserDAO::SaveInfamyFormat(con, userId, newInfamyLevel, newInfamyPoints, startLevel);
    });
}

void PersistenceManager::SaveInfamyPoints(int64_t userId, int64_t infamyPoints) {
    UpdateCacheFields(userId, {{"infamyPoints", std::to_string(infamyPoints)}});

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

void PersistenceManager::UpdateCrewLeader(int32_t crewId, uint64_t newLeaderUid) {
    PushTask([crewId, newLeaderUid](sql::Connection* con) { UserDAO::UpdateCrewLeader(con, crewId, newLeaderUid); });
}

void PersistenceManager::AddCrewPendingRequest(int32_t crewId, uint64_t playerUid) {
    PushTask([crewId, playerUid](sql::Connection* con) { UserDAO::AddCrewPendingRequest(con, crewId, playerUid); });
}

void PersistenceManager::RemoveCrewPendingRequest(int32_t crewId, uint64_t playerUid) {
    PushTask([crewId, playerUid](sql::Connection* con) { UserDAO::RemoveCrewPendingRequest(con, crewId, playerUid); });
}

void PersistenceManager::RemoveAllCrewPendingRequests(int32_t crewId) {
    PushTask([crewId](sql::Connection* con) { UserDAO::RemoveAllCrewPendingRequests(con, crewId); });
}

// =============================================================
// 업적 시스템
// =============================================================

void PersistenceManager::SaveAchievement(int64_t userId, int achievementId) {
    if (redis_.IsConnected()) {
        {
            std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
            auto it = playerCache_.find(userId);
            if (it != playerCache_.end()) {
                it->second.completedAchievements.push_back(achievementId);
            }
        }

        std::string key = PlayerCacheKey(userId);
        auto fields = redis_.HGetAll(key);
        if (!fields.empty() && fields.count("_v")) {
            std::string current = fields.count("completedAchievements") ? fields["completedAchievements"] : "";
            if (!current.empty()) current += ",";
            current += std::to_string(achievementId);
            redis_.HSet(key, "completedAchievements", current);
        }
    }

    PushTask(
        [userId, achievementId](sql::Connection* con) { UserDAO::SaveUserAchievement(con, userId, achievementId); });
}

void PersistenceManager::SaveCounter(int64_t userId, const std::string& key, int64_t value) {
    if (redis_.IsConnected()) {
        {
            std::unique_lock<std::shared_mutex> lock(playerCacheMutex_);
            auto it = playerCache_.find(userId);
            if (it != playerCache_.end()) {
                auto& counters = it->second.counters;
                bool found = false;
                for (auto& p : counters) {
                    if (p.first == key) {
                        p.second = value;
                        found = true;
                        break;
                    }
                }
                if (!found) counters.emplace_back(key, value);
            }
        }

        std::string cacheKey = PlayerCacheKey(userId);
        auto fields = redis_.HGetAll(cacheKey);
        if (!fields.empty() && fields.count("_v")) {
            auto counters =
                PlayerCacheSerializer::DeserializeCounters(fields.count("counters") ? fields["counters"] : "");
            bool found = false;
            for (auto& p : counters) {
                if (p.first == key) {
                    p.second = value;
                    found = true;
                    break;
                }
            }
            if (!found) counters.emplace_back(key, value);
            redis_.HSet(cacheKey, "counters", PlayerCacheSerializer::SerializeCounters(counters));
        }
    }

    PushTask([userId, key, value](sql::Connection* con) { UserDAO::SaveUserCounter(con, userId, key, value); });
}

// =============================================================
// 닉네임 변경
// =============================================================

void PersistenceManager::UpdateNickname(int64_t userId, const std::string& newNickname,
                                        std::function<void(bool)> callback) {
    PushTask([this, userId, newNickname, callback](sql::Connection* con) {
        bool success = UserDAO::UpdateNickname(con, userId, newNickname);

        if (success) {
            UpdateCacheFields(userId, {{"nickname", newNickname}});
        }

        if (callback) callback(success);
    });
}

// =============================================================
// 프로필 아이콘 변경
// =============================================================

void PersistenceManager::UpdateProfileIcon(int64_t userId, int32_t newIconId, std::function<void(bool)> callback) {
    PushTask([this, userId, newIconId, callback](sql::Connection* con) {
        bool success = UserDAO::UpdateProfileIcon(con, userId, newIconId);

        if (success) {
            UpdateCacheFields(userId, {{"iconId", std::to_string(newIconId)}});
        }

        if (callback) callback(success);
    });
}

// =============================================================
// 작업 큐
// =============================================================

void PersistenceManager::PushTask(std::function<void(sql::Connection*)> task) {
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        taskQueue_.push({std::move(task), true});
    }
    cv_.notify_one();
}

void PersistenceManager::PushAsyncTask(std::function<void()> task) {
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        taskQueue_.push({[t = std::move(task)](sql::Connection*) { t(); }, false});
    }
    cv_.notify_one();
}

void PersistenceManager::WorkerLoop() {
    while (running_) {
        WorkerTask wt;
        {
            std::unique_lock<std::mutex> lock(queueMutex_);
            cv_.wait(lock, [this] { return !taskQueue_.empty() || !running_; });

            if (!running_ && taskQueue_.empty()) {
                break;
            }

            if (!taskQueue_.empty()) {
                wt = std::move(taskQueue_.front());
                taskQueue_.pop();
            }
        }

        if (!wt.fn) continue;

        if (wt.needsDb) {
            sql::Connection* con = DBConnectionPool::Instance().Borrow();
            if (con) {
                try {
                    wt.fn(con);
                } catch (std::exception& e) {
                    std::cerr << "ERROR: [Persistence] DB Task Error: " << e.what() << std::endl;
                }
                DBConnectionPool::Instance().Return(con);
            } else {
                std::cerr << "ERROR: [Persistence] DB Connection Borrow Failed" << std::endl;
            }
        } else {
            wt.fn(nullptr);
        }
    }
}
