#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "../../Persistence/RedisClient.h"

/**
 * LeaderboardManager: Redis Sorted Set 기반 실시간 리더보드
 *
 * 리더보드 타입:
 *   0 = 레벨 (score = level * 1,000,000 + exp, 레벨 같으면 경험치로 정렬)
 *   1 = 크레딧 (score = credits)
 *   2 = 악명 (score = infamyLevel * 1,000,000 + infamyPoints)
 *
 * member = std::to_string(playerId)
 * 닉네임은 별도 Hash에 저장: HSET leaderboard:nicknames {playerId} {nickname}
 */
class LeaderboardManager {
   public:
    struct Entry {
        int32_t rank;
        int64_t playerId;
        std::string nickname;
        int64_t score;
    };

    void Initialize(RedisClient* redis) {
        redis_ = redis;
    }

    // ===== 점수 업데이트 =====

    void UpdateLevel(int64_t playerId, const std::string& nickname, int32_t level, int64_t exp) {
        if (!redis_ || !redis_->IsConnected()) return;
        double score = static_cast<double>(level) * 1000000.0 + static_cast<double>(exp);
        redis_->ZAdd(KeyForType(0), score, std::to_string(playerId));
        redis_->HSet(KeyNicknames(), std::to_string(playerId), nickname);
    }

    void UpdateCredits(int64_t playerId, const std::string& nickname, int64_t credits) {
        if (!redis_ || !redis_->IsConnected()) return;
        redis_->ZAdd(KeyForType(1), static_cast<double>(credits), std::to_string(playerId));
        redis_->HSet(KeyNicknames(), std::to_string(playerId), nickname);
    }

    void UpdateInfamy(int64_t playerId, const std::string& nickname, int32_t infamyLevel, int64_t infamyPoints) {
        if (!redis_ || !redis_->IsConnected()) return;
        double score = static_cast<double>(infamyLevel) * 1000000.0 + static_cast<double>(infamyPoints);
        redis_->ZAdd(KeyForType(2), score, std::to_string(playerId));
        redis_->HSet(KeyNicknames(), std::to_string(playerId), nickname);
    }

    // 닉변 시 닉네임 hash만 업데이트 (Sorted Set member는 playerId라 변경 불필요)
    void UpdateNickname(int64_t playerId, const std::string& newNickname) {
        if (!redis_ || !redis_->IsConnected()) return;
        redis_->HSet(KeyNicknames(), std::to_string(playerId), newNickname);
    }

    // 유저 삭제 시 리더보드에서 제거
    void RemovePlayer(int64_t playerId) {
        if (!redis_ || !redis_->IsConnected()) return;
        std::string pidStr = std::to_string(playerId);
        for (int type = 0; type <= 2; ++type) {
            redis_->ZRem(KeyForType(type), pidStr);
        }
    }

    // ===== 조회 =====

    // Top N 조회 (기본 50명)
    std::vector<Entry> GetTopN(int type, int count = 50) {
        std::vector<Entry> result;
        if (!redis_ || !redis_->IsConnected()) return result;

        auto raw = redis_->ZRevRangeWithScores(KeyForType(type), 0, count - 1);
        auto nicknames = redis_->HGetAll(KeyNicknames());

        int rank = 1;
        for (const auto& [member, score] : raw) {
            Entry entry;
            entry.rank = rank++;
            try { entry.playerId = std::stoll(member); } catch (...) { entry.playerId = 0; }
            auto it = nicknames.find(member);
            entry.nickname = (it != nicknames.end()) ? it->second : "Unknown";
            entry.score = static_cast<int64_t>(score);
            result.push_back(entry);
        }
        return result;
    }

    // 특정 유저 순위 조회 (1-based, 0이면 없음)
    int32_t GetRank(int type, int64_t playerId) {
        if (!redis_ || !redis_->IsConnected()) return 0;
        int64_t rank = redis_->ZRevRank(KeyForType(type), std::to_string(playerId));
        if (rank < 0) return 0;
        return static_cast<int32_t>(rank + 1);
    }

    // 특정 유저 점수 조회
    int64_t GetScore(int type, int64_t playerId) {
        if (!redis_ || !redis_->IsConnected()) return 0;
        double score = redis_->ZScore(KeyForType(type), std::to_string(playerId));
        if (score < 0) return 0;
        return static_cast<int64_t>(score);
    }

   private:
    static std::string KeyForType(int type) {
        return "leaderboard:" + std::to_string(type);
    }

    static std::string KeyNicknames() {
        return "leaderboard:nicknames";
    }

    RedisClient* redis_ = nullptr;
};
