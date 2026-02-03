#include "RedisClient.h"

#include <iostream>

RedisClient::~RedisClient() {
    Disconnect();
}

bool RedisClient::Connect(const std::string& host, int port) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (ctx_) {
        redisFree(ctx_);
        ctx_ = nullptr;
    }

    struct timeval timeout = {1, 500000};  // 1.5초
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

bool RedisClient::IsConnected() {
    std::lock_guard<std::mutex> lock(mutex_);
    return ctx_ != nullptr;
}

// ===== String 명령어 =====

void RedisClient::Set(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return;

    redisReply* reply = (redisReply*)redisCommand(ctx_, "SET %s %s", key.c_str(), value.c_str());
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] SET Failed" << std::endl;
    }
}

std::string RedisClient::Get(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return "";

    redisReply* reply = (redisReply*)redisCommand(ctx_, "GET %s", key.c_str());
    if (reply) {
        std::string result;
        if (reply->type == REDIS_REPLY_STRING && reply->str) {
            result.assign(reply->str, reply->len);
        }
        freeReplyObject(reply);
        return result;
    }

    std::cerr << "[Redis] GET Failed" << std::endl;
    return "";
}

// ===== List 명령어 =====

void RedisClient::LPush(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return;

    redisReply* reply = (redisReply*)redisCommand(ctx_, "LPUSH %s %s", key.c_str(), value.c_str());
    if (reply) freeReplyObject(reply);

    // 최신 50개 유지
    reply = (redisReply*)redisCommand(ctx_, "LTRIM %s 0 49", key.c_str());
    if (reply) freeReplyObject(reply);
}

// ===== Hash 명령어 =====

void RedisClient::HSet(const std::string& key, const std::string& field, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return;

    const char* argv[] = {"HSET", key.c_str(), field.c_str(), value.c_str()};
    size_t argvlen[] = {4, key.size(), field.size(), value.size()};

    redisReply* reply = (redisReply*)redisCommandArgv(ctx_, 4, argv, argvlen);
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] HSET Failed" << std::endl;
    }
}

void RedisClient::HMSet(const std::string& key,
                         const std::vector<std::pair<std::string, std::string>>& fields) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_ || fields.empty()) return;

    // argv: "HMSET" key field1 val1 field2 val2 ...
    size_t argc = 2 + fields.size() * 2;
    std::vector<const char*> argv(argc);
    std::vector<size_t> argvlen(argc);

    static const std::string cmd = "HMSET";
    argv[0] = cmd.c_str();
    argvlen[0] = cmd.size();
    argv[1] = key.c_str();
    argvlen[1] = key.size();

    for (size_t i = 0; i < fields.size(); ++i) {
        argv[2 + i * 2] = fields[i].first.c_str();
        argvlen[2 + i * 2] = fields[i].first.size();
        argv[2 + i * 2 + 1] = fields[i].second.c_str();
        argvlen[2 + i * 2 + 1] = fields[i].second.size();
    }

    redisReply* reply =
        (redisReply*)redisCommandArgv(ctx_, static_cast<int>(argc), argv.data(), argvlen.data());
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] HMSET Failed" << std::endl;
    }
}

std::unordered_map<std::string, std::string> RedisClient::HGetAll(const std::string& key) {
    std::unordered_map<std::string, std::string> result;
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return result;

    redisReply* reply = (redisReply*)redisCommand(ctx_, "HGETALL %s", key.c_str());
    if (reply) {
        if (reply->type == REDIS_REPLY_ARRAY && reply->elements > 0) {
            for (size_t i = 0; i + 1 < reply->elements; i += 2) {
                std::string field(reply->element[i]->str, reply->element[i]->len);
                std::string value(reply->element[i + 1]->str, reply->element[i + 1]->len);
                result[field] = value;
            }
        }
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] HGETALL Failed" << std::endl;
    }

    return result;
}

// ===== Sorted Set 명령어 =====

void RedisClient::ZAdd(const std::string& key, double score, const std::string& member) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return;

    redisReply* reply =
        (redisReply*)redisCommand(ctx_, "ZADD %s %f %s", key.c_str(), score, member.c_str());
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] ZADD Failed" << std::endl;
    }
}

int64_t RedisClient::ZRevRank(const std::string& key, const std::string& member) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return -1;

    redisReply* reply =
        (redisReply*)redisCommand(ctx_, "ZREVRANK %s %s", key.c_str(), member.c_str());
    if (reply) {
        int64_t rank = -1;
        if (reply->type == REDIS_REPLY_INTEGER) {
            rank = reply->integer;
        }
        freeReplyObject(reply);
        return rank;
    }

    std::cerr << "[Redis] ZREVRANK Failed" << std::endl;
    return -1;
}

std::vector<std::pair<std::string, double>> RedisClient::ZRevRangeWithScores(
    const std::string& key, int start, int stop) {
    std::vector<std::pair<std::string, double>> result;
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return result;

    redisReply* reply =
        (redisReply*)redisCommand(ctx_, "ZREVRANGE %s %d %d WITHSCORES", key.c_str(), start, stop);
    if (reply) {
        if (reply->type == REDIS_REPLY_ARRAY && reply->elements > 0) {
            for (size_t i = 0; i + 1 < reply->elements; i += 2) {
                std::string member(reply->element[i]->str, reply->element[i]->len);
                double score = std::stod(std::string(reply->element[i + 1]->str, reply->element[i + 1]->len));
                result.emplace_back(member, score);
            }
        }
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] ZREVRANGE Failed" << std::endl;
    }

    return result;
}

double RedisClient::ZScore(const std::string& key, const std::string& member) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return -1.0;

    redisReply* reply =
        (redisReply*)redisCommand(ctx_, "ZSCORE %s %s", key.c_str(), member.c_str());
    if (reply) {
        double score = -1.0;
        if (reply->type == REDIS_REPLY_STRING && reply->str) {
            score = std::stod(std::string(reply->str, reply->len));
        }
        freeReplyObject(reply);
        return score;
    }

    std::cerr << "[Redis] ZSCORE Failed" << std::endl;
    return -1.0;
}

// ===== Pub/Sub 명령어 =====

int64_t RedisClient::Publish(const std::string& channel, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return -1;

    redisReply* reply =
        (redisReply*)redisCommand(ctx_, "PUBLISH %s %s", channel.c_str(), message.c_str());
    if (reply) {
        int64_t receivers = 0;
        if (reply->type == REDIS_REPLY_INTEGER) {
            receivers = reply->integer;
        }
        freeReplyObject(reply);
        return receivers;
    }

    std::cerr << "[Redis] PUBLISH Failed" << std::endl;
    return -1;
}

// ===== Atomic Counter 명령어 =====

int64_t RedisClient::Incr(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return -1;

    redisReply* reply = (redisReply*)redisCommand(ctx_, "INCR %s", key.c_str());
    if (reply) {
        int64_t val = 0;
        if (reply->type == REDIS_REPLY_INTEGER) {
            val = reply->integer;
        }
        freeReplyObject(reply);
        return val;
    }

    std::cerr << "[Redis] INCR Failed" << std::endl;
    return -1;
}

// ===== Key 명령어 =====

void RedisClient::Del(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return;

    redisReply* reply = (redisReply*)redisCommand(ctx_, "DEL %s", key.c_str());
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] DEL Failed" << std::endl;
    }
}

void RedisClient::Expire(const std::string& key, int seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!ctx_) return;

    redisReply* reply = (redisReply*)redisCommand(ctx_, "EXPIRE %s %d", key.c_str(), seconds);
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] EXPIRE Failed" << std::endl;
    }
}
