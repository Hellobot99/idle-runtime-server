#pragma once

#include <hiredis/hiredis.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

// Redis Pub/Sub 구독 전용 클래스
// SUBSCRIBE는 blocking이므로 별도 연결 + 전용 스레드 사용
// PUBLISH는 메인 RedisClient를 통해 수행
class RedisPubSub {
   public:
    // 메시지 수신 콜백: (channel, message)
    using MessageHandler = std::function<void(const std::string& channel, const std::string& message)>;

    RedisPubSub() = default;
    ~RedisPubSub();

    // 구독용 별도 Redis 연결 생성 + 리스너 스레드 시작
    bool Start(const std::string& host, int port);

    // 리스너 스레드 종료 + 연결 해제
    void Stop();

    // 채널 구독 등록 (Start 호출 전에 핸들러 등록 가능)
    void Subscribe(const std::string& channel, MessageHandler handler);

   private:
    void ListenerLoop();

    redisContext* subCtx_ = nullptr;
    std::atomic<bool> running_{false};
    std::thread listenerThread_;

    std::mutex handlerMutex_;
    std::unordered_map<std::string, MessageHandler> handlers_;

    std::string host_;
    int port_ = 6379;
};
