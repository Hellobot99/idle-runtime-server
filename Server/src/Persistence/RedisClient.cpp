#include "RedisClient.h"

#include <iostream>

bool RedisClient::IsConnected() {
    return true;  // 풀이 관리하므로 항상 true
}

// ===== String 명령어 =====

void RedisClient::Set(const std::string& key, const std::string& value) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return;

    redisReply* reply = (redisReply*)redisCommand(ctx, "SET %s %s", key.c_str(), value.c_str());
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] SET Failed" << std::endl;
    }
    pool.Return(ctx);
}

std::string RedisClient::Get(const std::string& key) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return "";

    redisReply* reply = (redisReply*)redisCommand(ctx, "GET %s", key.c_str());
    std::string result;
    if (reply) {
        if (reply->type == REDIS_REPLY_STRING && reply->str) {
            result.assign(reply->str, reply->len);
        }
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] GET Failed" << std::endl;
    }

    pool.Return(ctx);
    return result;
}

// ===== List 명령어 =====

void RedisClient::LPush(const std::string& key, const std::string& value) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return;

    redisReply* reply = (redisReply*)redisCommand(ctx, "LPUSH %s %s", key.c_str(), value.c_str());
    if (reply) freeReplyObject(reply);

    // 최신 50개 유지
    reply = (redisReply*)redisCommand(ctx, "LTRIM %s 0 49", key.c_str());
    if (reply) freeReplyObject(reply);

    pool.Return(ctx);
}

// ===== Hash 명령어 =====

void RedisClient::HSet(const std::string& key, const std::string& field, const std::string& value) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return;

    const char* argv[] = {"HSET", key.c_str(), field.c_str(), value.c_str()};
    size_t argvlen[] = {4, key.size(), field.size(), value.size()};

    redisReply* reply = (redisReply*)redisCommandArgv(ctx, 4, argv, argvlen);
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] HSET Failed" << std::endl;
    }

    pool.Return(ctx);
}

void RedisClient::HMSet(const std::string& key, const std::vector<std::pair<std::string, std::string>>& fields) {
    if (fields.empty()) return;

    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return;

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

    redisReply* reply = (redisReply*)redisCommandArgv(ctx, static_cast<int>(argc), argv.data(), argvlen.data());
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] HMSET Failed" << std::endl;
    }

    pool.Return(ctx);
}

std::unordered_map<std::string, std::string> RedisClient::HGetAll(const std::string& key) {
    std::unordered_map<std::string, std::string> result;
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return result;

    redisReply* reply = (redisReply*)redisCommand(ctx, "HGETALL %s", key.c_str());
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

    pool.Return(ctx);
    return result;
}

// ===== Sorted Set 명령어 =====

void RedisClient::ZAdd(const std::string& key, double score, const std::string& member) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return;

    redisReply* reply = (redisReply*)redisCommand(ctx, "ZADD %s %f %s", key.c_str(), score, member.c_str());
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] ZADD Failed" << std::endl;
    }

    pool.Return(ctx);
}

void RedisClient::ZRem(const std::string& key, const std::string& member) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return;

    redisReply* reply = (redisReply*)redisCommand(ctx, "ZREM %s %s", key.c_str(), member.c_str());
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] ZREM Failed" << std::endl;
    }

    pool.Return(ctx);
}

int64_t RedisClient::ZRevRank(const std::string& key, const std::string& member) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return -1;

    redisReply* reply = (redisReply*)redisCommand(ctx, "ZREVRANK %s %s", key.c_str(), member.c_str());
    int64_t rank = -1;
    if (reply) {
        if (reply->type == REDIS_REPLY_INTEGER) {
            rank = reply->integer;
        }
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] ZREVRANK Failed" << std::endl;
    }

    pool.Return(ctx);
    return rank;
}

std::vector<std::pair<std::string, double>> RedisClient::ZRevRangeWithScores(const std::string& key, int start,
                                                                             int stop) {
    std::vector<std::pair<std::string, double>> result;
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return result;

    redisReply* reply = (redisReply*)redisCommand(ctx, "ZREVRANGE %s %d %d WITHSCORES", key.c_str(), start, stop);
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

    pool.Return(ctx);
    return result;
}

double RedisClient::ZScore(const std::string& key, const std::string& member) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return -1.0;

    redisReply* reply = (redisReply*)redisCommand(ctx, "ZSCORE %s %s", key.c_str(), member.c_str());
    double score = -1.0;
    if (reply) {
        if (reply->type == REDIS_REPLY_STRING && reply->str) {
            score = std::stod(std::string(reply->str, reply->len));
        }
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] ZSCORE Failed" << std::endl;
    }

    pool.Return(ctx);
    return score;
}

// ===== Pub/Sub 명령어 =====

int64_t RedisClient::Publish(const std::string& channel, const std::string& message) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return -1;

    redisReply* reply = (redisReply*)redisCommand(ctx, "PUBLISH %s %s", channel.c_str(), message.c_str());
    int64_t receivers = -1;
    if (reply) {
        if (reply->type == REDIS_REPLY_INTEGER) {
            receivers = reply->integer;
        }
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] PUBLISH Failed" << std::endl;
    }

    pool.Return(ctx);
    return receivers;
}

// ===== Atomic Counter 명령어 =====

int64_t RedisClient::Incr(const std::string& key) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return -1;

    redisReply* reply = (redisReply*)redisCommand(ctx, "INCR %s", key.c_str());
    int64_t val = -1;
    if (reply) {
        if (reply->type == REDIS_REPLY_INTEGER) {
            val = reply->integer;
        }
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] INCR Failed" << std::endl;
    }

    pool.Return(ctx);
    return val;
}

// ===== Key 명령어 =====

void RedisClient::Del(const std::string& key) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return;

    redisReply* reply = (redisReply*)redisCommand(ctx, "DEL %s", key.c_str());
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] DEL Failed" << std::endl;
    }

    pool.Return(ctx);
}

void RedisClient::Expire(const std::string& key, int seconds) {
    auto& pool = RedisConnectionPool::Instance();
    auto* ctx = pool.Borrow();
    if (!ctx) return;

    redisReply* reply = (redisReply*)redisCommand(ctx, "EXPIRE %s %d", key.c_str(), seconds);
    if (reply) {
        freeReplyObject(reply);
    } else {
        std::cerr << "[Redis] EXPIRE Failed" << std::endl;
    }

    pool.Return(ctx);
}
