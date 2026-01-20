#include "RedisClient.h"
#include <iostream>

RedisClient::~RedisClient() {
    Disconnect(); // 객체 소멸 시 안전하게 연결 해제
}

bool RedisClient::Connect(const std::string& host, int port) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // 이미 연결되어 있다면 해제하고 재연결 시도
    if (ctx_) {
        redisFree(ctx_);
        ctx_ = nullptr;
    }

    // 타임아웃 설정 (선택 사항: 1.5초)
    struct timeval timeout = { 1, 500000 }; 
    ctx_ = redisConnectWithTimeout(host.c_str(), port, timeout);

    if (ctx_ == nullptr || ctx_->err) {
        if (ctx_) {
            std::cerr << "[Redis] Connection Error: " << ctx_->errstr << std::endl;
            redisFree(ctx_);
            ctx_ = nullptr;
        } else {
            std::cerr << "[Redis] Connection Error: Can't allocate redis context" << std::endl;
        }
        return false;
    }

    return true;
}

void RedisClient::Disconnect() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (ctx_) {
        redisFree(ctx_);
        ctx_ = nullptr;
    }
}

void RedisClient::Set(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return;

    redisReply* reply = (redisReply*)redisCommand(ctx_, "SET %s %s", key.c_str(), value.c_str());
    if (reply) {
        freeReplyObject(reply);
    } else {
        // 커맨드 실패 시 (연결 끊김 등) 로그
        std::cerr << "[Redis] SET Failed (Connection lost?)" << std::endl;
    }
}

void RedisClient::LPush(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return;

    // 1. PUSH
    redisReply* reply = (redisReply*)redisCommand(ctx_, "LPUSH %s %s", key.c_str(), value.c_str());
    if (reply) freeReplyObject(reply);

    // 2. LTRIM (최신 50개 유지)
    // 데이터가 무한정 늘어나는 것을 방지하기 위해 50개까지만 자름
    reply = (redisReply*)redisCommand(ctx_, "LTRIM %s 0 49", key.c_str());
    if (reply) freeReplyObject(reply);
}