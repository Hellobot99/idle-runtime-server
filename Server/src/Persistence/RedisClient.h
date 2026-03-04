// src/Persistence/RedisClient.h
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "RedisConnectionPool.h"

class RedisClient {
   public:
    RedisClient() = default;
    ~RedisClient() = default;

    // 연결 상태 확인
    bool IsConnected();

    // ===== String 명령어 =====
    void Set(const std::string& key, const std::string& value);
    std::string Get(const std::string& key);

    // ===== List 명령어 =====
    void LPush(const std::string& key, const std::string& value);

    // ===== Hash 명령어 =====
    void HSet(const std::string& key, const std::string& field, const std::string& value);
    void HMSet(const std::string& key, const std::vector<std::pair<std::string, std::string>>& fields);
    std::unordered_map<std::string, std::string> HGetAll(const std::string& key);

    // ===== Sorted Set 명령어 =====
    void ZAdd(const std::string& key, double score, const std::string& member);
    void ZRem(const std::string& key, const std::string& member);
    int64_t ZRevRank(const std::string& key, const std::string& member);
    std::vector<std::pair<std::string, double>> ZRevRangeWithScores(const std::string& key, int start, int stop);
    double ZScore(const std::string& key, const std::string& member);

    // ===== Pub/Sub 명령어 =====
    int64_t Publish(const std::string& channel, const std::string& message);

    // ===== Atomic Counter 명령어 =====
    int64_t Incr(const std::string& key);

    // ===== Key 명령어 =====
    void Del(const std::string& key);
    void Expire(const std::string& key, int seconds);
};
