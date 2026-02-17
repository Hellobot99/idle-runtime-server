#include "RedisConnectionPool.h"

#include <iostream>

RedisConnectionPool& RedisConnectionPool::Instance() {
    static RedisConnectionPool instance;
    return instance;
}

RedisConnectionPool::RedisConnectionPool() {}

RedisConnectionPool::~RedisConnectionPool() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto* ctx : connections_) {
        redisFree(ctx);
    }
    connections_.clear();
}

void RedisConnectionPool::Initialize(const std::string& host, int port, int poolSize) {
    host_ = host;
    port_ = port;

    std::lock_guard<std::mutex> lock(mutex_);

    for (int i = 0; i < poolSize; ++i) {
        redisContext* ctx = CreateConnection();
        if (ctx) {
            connections_.push_back(ctx);
        }
    }
    std::cout << "[RedisConnectionPool] Initialized with " << connections_.size() << " connections." << std::endl;
}

redisContext* RedisConnectionPool::Borrow() {
    std::unique_lock<std::mutex> lock(mutex_);

    // 풀이 비었으면 반납될 때까지 대기
    cv_.wait(lock, [this] { return !connections_.empty(); });

    redisContext* ctx = connections_.back();
    connections_.pop_back();

    // 연결이 끊겼으면 재연결
    if (ctx->err) {
        redisFree(ctx);
        return CreateConnection();
    }

    return ctx;
}

void RedisConnectionPool::Return(redisContext* ctx) {
    if (!ctx) return;

    std::lock_guard<std::mutex> lock(mutex_);
    connections_.push_back(ctx);
    cv_.notify_one();
}

redisContext* RedisConnectionPool::CreateConnection() {
    struct timeval timeout = {1, 500000};  // 1.5초
    redisContext* ctx = redisConnectWithTimeout(host_.c_str(), port_, timeout);

    if (!ctx || ctx->err) {
        if (ctx) {
            std::cerr << "[RedisPool] Connection Error: " << ctx->errstr << std::endl;
            redisFree(ctx);
        } else {
            std::cerr << "[RedisPool] Connection Error: Can't allocate redis context" << std::endl;
        }
        return nullptr;
    }

    return ctx;
}
