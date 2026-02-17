#pragma once

#include <hiredis/hiredis.h>

#include <condition_variable>
#include <mutex>
#include <string>
#include <vector>

class RedisConnectionPool {
   public:
    // 싱글톤 인스턴스 접근
    static RedisConnectionPool& Instance();

    // 초기화
    void Initialize(const std::string& host, int port, int poolSize);

    // 연결 대여
    redisContext* Borrow();

    // 연결 반납
    void Return(redisContext* con);

    // 복사 생성자 및 대입 연산자 삭제 (싱글톤 보장)
    RedisConnectionPool(const RedisConnectionPool&) = delete;
    void operator=(const RedisConnectionPool&) = delete;

   private:
    // 생성자와 소멸자를 private으로 숨김
    RedisConnectionPool();
    ~RedisConnectionPool();

    // 내부 헬퍼 함수
    redisContext* CreateConnection();

   private:
    std::vector<redisContext*> connections_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::string host_;
    int port_;
};