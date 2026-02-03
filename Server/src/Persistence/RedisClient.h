// src/Persistence/RedisClient.h
#pragma once

#include <hiredis/hiredis.h>

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class RedisClient {
   public:
    RedisClient() = default;
    ~RedisClient();

    // 연결
    bool Connect(const std::string& host, int port);

    // 연결 해제
    void Disconnect();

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
    // 내림차순 순위 조회 (0-based, -1이면 없음)
    int64_t ZRevRank(const std::string& key, const std::string& member);
    // 내림차순 Top N 조회 (member, score 쌍)
    std::vector<std::pair<std::string, double>> ZRevRangeWithScores(const std::string& key, int start, int stop);
    // 점수 조회 (없으면 -1)
    double ZScore(const std::string& key, const std::string& member);

    // ===== Pub/Sub 명령어 =====
    // PUBLISH: 채널에 메시지 발행 (수신자 수 반환)
    int64_t Publish(const std::string& channel, const std::string& message);

    // ===== Atomic Counter 명령어 =====
    // INCR: 값을 1 증가시키고 결과 반환 (키 없으면 0에서 시작)
    int64_t Incr(const std::string& key);

    // ===== Key 명령어 =====
    void Del(const std::string& key);
    void Expire(const std::string& key, int seconds);

   private:
    redisContext* ctx_ = nullptr;
    std::mutex mutex_;
};
