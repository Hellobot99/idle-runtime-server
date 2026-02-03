#include "RedisPubSub.h"

#include <iostream>

RedisPubSub::~RedisPubSub() {
    Stop();
}

bool RedisPubSub::Start(const std::string& host, int port) {
    host_ = host;
    port_ = port;

    // 구독 전용 별도 연결
    struct timeval timeout = {1, 500000};
    subCtx_ = redisConnectWithTimeout(host.c_str(), port, timeout);
    if (!subCtx_ || subCtx_->err) {
        if (subCtx_) {
            std::cerr << "[RedisPubSub] Connection Error: " << subCtx_->errstr << std::endl;
            redisFree(subCtx_);
            subCtx_ = nullptr;
        }
        return false;
    }

    // 등록된 채널들을 구독
    {
        std::lock_guard<std::mutex> lock(handlerMutex_);
        for (auto& [channel, _] : handlers_) {
            redisReply* reply =
                (redisReply*)redisCommand(subCtx_, "SUBSCRIBE %s", channel.c_str());
            if (reply) {
                freeReplyObject(reply);
            }
        }
    }

    running_ = true;
    listenerThread_ = std::thread(&RedisPubSub::ListenerLoop, this);

    std::cout << "[RedisPubSub] Started. Listening on " << handlers_.size() << " channel(s)." << std::endl;
    return true;
}

void RedisPubSub::Stop() {
    if (!running_) return;
    running_ = false;

    // 구독 연결 강제 해제 → redisGetReply 블로킹 탈출
    if (subCtx_) {
        // 타임아웃 설정으로 블로킹 탈출 유도
        struct timeval tv = {0, 100000};  // 100ms
        redisSetTimeout(subCtx_, tv);
    }

    if (listenerThread_.joinable()) {
        listenerThread_.join();
    }

    if (subCtx_) {
        redisFree(subCtx_);
        subCtx_ = nullptr;
    }

    std::cout << "[RedisPubSub] Stopped." << std::endl;
}

void RedisPubSub::Subscribe(const std::string& channel, MessageHandler handler) {
    std::lock_guard<std::mutex> lock(handlerMutex_);
    handlers_[channel] = std::move(handler);

    // 이미 실행 중이면 즉시 구독 전송
    if (running_ && subCtx_) {
        redisReply* reply =
            (redisReply*)redisCommand(subCtx_, "SUBSCRIBE %s", channel.c_str());
        if (reply) {
            freeReplyObject(reply);
        }
    }
}

void RedisPubSub::ListenerLoop() {
    while (running_) {
        if (!subCtx_) break;

        redisReply* reply = nullptr;
        int status = redisGetReply(subCtx_, (void**)&reply);

        if (status != REDIS_OK || !reply) {
            if (running_) {
                std::cerr << "[RedisPubSub] redisGetReply error, reconnecting..." << std::endl;
                // 재연결 시도
                redisFree(subCtx_);
                subCtx_ = nullptr;

                std::this_thread::sleep_for(std::chrono::seconds(1));

                struct timeval timeout = {1, 500000};
                subCtx_ = redisConnectWithTimeout(host_.c_str(), port_, timeout);
                if (!subCtx_ || subCtx_->err) {
                    if (subCtx_) {
                        redisFree(subCtx_);
                        subCtx_ = nullptr;
                    }
                    std::cerr << "[RedisPubSub] Reconnect failed, retrying..." << std::endl;
                    std::this_thread::sleep_for(std::chrono::seconds(2));
                    continue;
                }

                // 채널 재구독
                std::lock_guard<std::mutex> lock(handlerMutex_);
                for (auto& [channel, _] : handlers_) {
                    redisReply* subReply =
                        (redisReply*)redisCommand(subCtx_, "SUBSCRIBE %s", channel.c_str());
                    if (subReply) freeReplyObject(subReply);
                }
            }
            continue;
        }

        // Pub/Sub 메시지 형식: ["message", channel, payload]
        if (reply->type == REDIS_REPLY_ARRAY && reply->elements == 3) {
            std::string type(reply->element[0]->str, reply->element[0]->len);
            if (type == "message") {
                std::string channel(reply->element[1]->str, reply->element[1]->len);
                std::string message(reply->element[2]->str, reply->element[2]->len);

                MessageHandler handler;
                {
                    std::lock_guard<std::mutex> lock(handlerMutex_);
                    auto it = handlers_.find(channel);
                    if (it != handlers_.end()) {
                        handler = it->second;
                    }
                }

                if (handler) {
                    try {
                        handler(channel, message);
                    } catch (const std::exception& e) {
                        std::cerr << "[RedisPubSub] Handler error on channel '"
                                  << channel << "': " << e.what() << std::endl;
                    }
                }
            }
        }

        freeReplyObject(reply);
    }
}
