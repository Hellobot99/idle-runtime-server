#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "../../Persistence/RedisClient.h"

/**
 * LeaderboardManager: Redis Sorted Set 기반 실시간 리더보드
 *
 * 리더보드 타입:
 *   0 = 레벨 (score = level)
 *   1 = 크레딧 (score = credits)
 *   2 = 악명 (score = infamyLevel * 1,000,000 + infamyPoints)
 *
 * member = "playerId:nickname"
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
        redis_->ZAdd(KeyForType(0), static_cast<double>(level), MakeMember(playerId, nickname));
    }

    void UpdateCredits(int64_t playerId, const std::string& nickname, int64_t credits) {
        if (!redis_ || !redis_->IsConnected()) return;
        redis_->ZAdd(KeyForType(1), static_cast<double>(credits), MakeMember(playerId, nickname));
    }

    void UpdateInfamy(int64_t playerId, const std::string& nickname, int32_t infamyLevel, int64_t infamyPoints) {
        if (!redis_ || !redis_->IsConnected()) return;
        double score = static_cast<double>(infamyLevel) * 1000000.0 + static_cast<double>(infamyPoints);
        redis_->ZAdd(KeyForType(2), score, MakeMember(playerId, nickname));
    }

    // 닉변 시: 기존 member 제거 후 새 닉네임으로 재등록
    void RenamePlayer(int64_t playerId, const std::string& oldNickname, const std::string& newNickname,
                      int32_t level, int64_t credits, int32_t infamyLevel, int64_t infamyPoints) {
        if (!redis_ || !redis_->IsConnected()) return;
        std::string oldMember = MakeMember(playerId, oldNickname);
        for (int type = 0; type <= 2; ++type) {
            redis_->ZRem(KeyForType(type), oldMember);
        }
        UpdateLevel(playerId, newNickname, level, 0);
        UpdateCredits(playerId, newNickname, credits);
        UpdateInfamy(playerId, newNickname, infamyLevel, infamyPoints);
    }

    // 유저 삭제 시
    void RemovePlayer(int64_t playerId, const std::string& nickname) {
        if (!redis_ || !redis_->IsConnected()) return;
        std::string member = MakeMember(playerId, nickname);
        for (int type = 0; type <= 2; ++type) {
            redis_->ZRem(KeyForType(type), member);
        }
    }

    // ===== 조회 =====

    std::vector<Entry> GetTopN(int type, int count = 50) {
        std::vector<Entry> result;
        if (!redis_ || !redis_->IsConnected()) return result;

        auto raw = redis_->ZRevRangeWithScores(KeyForType(type), 0, count - 1);
        int rank = 1;
        for (const auto& [member, score] : raw) {
            Entry entry;
            entry.rank = rank++;
            ParseMember(member, entry.playerId, entry.nickname);
            entry.score = static_cast<int64_t>(score);
            result.push_back(entry);
        }
        return result;
    }

    int32_t GetRank(int type, int64_t playerId, const std::string& nickname) {
        if (!redis_ || !redis_->IsConnected()) return 0;
        int64_t rank = redis_->ZRevRank(KeyForType(type), MakeMember(playerId, nickname));
        if (rank < 0) return 0;
        return static_cast<int32_t>(rank + 1);
    }

    int64_t GetScore(int type, int64_t playerId, const std::string& nickname) {
        if (!redis_ || !redis_->IsConnected()) return 0;
        double score = redis_->ZScore(KeyForType(type), MakeMember(playerId, nickname));
        if (score < 0) return 0;
        return static_cast<int64_t>(score);
    }

   private:
    static std::string KeyForType(int type) {
        return "leaderboard:" + std::to_string(type);
    }

    static std::string MakeMember(int64_t playerId, const std::string& nickname) {
        return std::to_string(playerId) + ":" + nickname;
    }

    static void ParseMember(const std::string& member, int64_t& playerId, std::string& nickname) {
        auto pos = member.find(':');
        if (pos != std::string::npos) {
            try { playerId = std::stoll(member.substr(0, pos)); } catch (...) { playerId = 0; }
            nickname = member.substr(pos + 1);
        } else {
            playerId = 0;
            nickname = member;
        }
    }

    RedisClient* redis_ = nullptr;
};
