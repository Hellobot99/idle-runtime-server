#pragma once

#include <string>

#include "RedisClient.h"

// Redis 기반 Rate Limiter (Fixed Window Counter 패턴)
// 키 형식: rl:{action}:{identifier}
// INCR로 카운터 증가, 첫 접근 시 EXPIRE로 윈도우 설정
class RateLimiter {
   public:
    RateLimiter() = default;

    void Initialize(RedisClient* redis) { redis_ = redis; }

    // 요청이 허용되면 true, 제한 초과면 false
    // action: 행동 종류 (예: "login", "chat", "room")
    // identifier: 식별자 (예: authKey, playerId)
    // maxRequests: 윈도우 내 최대 요청 수
    // windowSeconds: 윈도우 크기 (초)
    bool AllowRequest(const std::string& action, const std::string& identifier,
                      int maxRequests, int windowSeconds) {
        if (!redis_ || !redis_->IsConnected()) return true;  // Redis 장애 시 통과

        std::string key = "rl:" + action + ":" + identifier;
        int64_t count = redis_->Incr(key);

        if (count < 0) return true;  // Redis 오류 시 통과

        // 첫 번째 요청이면 윈도우 TTL 설정
        if (count == 1) {
            redis_->Expire(key, windowSeconds);
        }

        return count <= maxRequests;
    }

    // 특정 대상의 rate limit 카운터 초기화
    void Reset(const std::string& action, const std::string& identifier) {
        if (!redis_) return;
        redis_->Del("rl:" + action + ":" + identifier);
    }

   private:
    RedisClient* redis_ = nullptr;
};
