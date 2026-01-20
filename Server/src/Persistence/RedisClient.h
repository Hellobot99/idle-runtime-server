// src/Persistence/RedisClient.h
#pragma once

#include <hiredis/hiredis.h>
#include <string>
#include <mutex>

class RedisClient {
public:
    RedisClient() = default;
    ~RedisClient();

    // 연결
    bool Connect(const std::string& host, int port);
    
    // 연결 해제
    void Disconnect();

    // [Command] 간단한 SET (캐시 저장)
    void Set(const std::string& key, const std::string& value);

    // [Command] 리스트 PUSH (채팅 캐시 등) + 자동 Trim
    void LPush(const std::string& key, const std::string& value);

private:
    redisContext* ctx_ = nullptr;
    std::mutex mutex_;
};