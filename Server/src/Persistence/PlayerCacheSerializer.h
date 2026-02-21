#pragma once

#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "../Utils/Common.h"

/**
 * PlayerCacheSerializer: PlayerData <-> Redis Hash 필드 맵 변환
 *
 * Redis Hash 필드로 직렬화/역직렬화하여 유저 세션 캐싱에 사용.
 * 외부 의존성 없이 표준 라이브러리만 사용 (header-only).
 */
class PlayerCacheSerializer {
   public:
    using FieldMap = std::unordered_map<std::string, std::string>;

    // ===== 직렬화: PlayerData -> FieldMap =====
    static FieldMap Serialize(const PlayerData& data) {
        FieldMap m;

        // 기본 정보
        m["nickname"] = data.nickname;
        m["credits"] = std::to_string(data.credits);
        m["dia"] = std::to_string(data.dia);
        m["level"] = std::to_string(data.level);
        m["exp"] = std::to_string(data.exp);
        m["lastCpsCalcTime"] = std::to_string(data.lastCpsCalcTime);
        m["lastLogoutTime"] = std::to_string(data.lastLogoutTime);

        // 하드웨어
        m["cpuLevel"] = std::to_string(data.hardware.cpuLevel);
        m["ramLevel"] = std::to_string(data.hardware.ramLevel);
        m["networkLevel"] = std::to_string(data.hardware.networkLevel);

        // 악명
        m["infamyLevel"] = std::to_string(data.infamyLevel);
        m["infamyPoints"] = std::to_string(data.infamyPoints);

        // 메가코프
        m["mc_currentStageId"] = std::to_string(data.megaCorp.currentStageId);
        m["mc_maxClearedId"] = std::to_string(data.megaCorp.maxClearedId);
        m["mc_entryTime"] = std::to_string(data.megaCorp.entryTime);
        m["mc_totalCreditPerSec"] = std::to_string(data.megaCorp.totalCreditPerSec);
        m["mc_lastRewardTime"] = std::to_string(data.megaCorp.lastRewardTime);

        // 일일 던전
        m["dd_creditClears"] = std::to_string(data.dailyDungeon.creditClearCount);
        m["dd_toolClears"] = std::to_string(data.dailyDungeon.toolClearCount);
        m["dd_lastDate"] = data.dailyDungeon.lastClearDate;

        // 컬렉션 (콤마 구분)
        m["skills"] = SerializeIntVec(data.skills);
        m["ownedTools"] = SerializeIntVec(data.ownedTools);
        m["equippedTools"] = SerializeIntVec(data.equippedTools);
        m["completedAchievements"] = SerializeIntVec(data.completedAchievements);

        // 카운터 (파이프+등호 구분)
        m["counters"] = SerializeCounters(data.counters);

        // 크루
        m["crewId"] = std::to_string(data.crewId);

        // 프로필
        m["iconId"] = std::to_string(data.iconId);

        // 캐시 버전
        m["_v"] = "1";

        return m;
    }

    // ===== 역직렬화: FieldMap -> PlayerData =====
    static bool Deserialize(const FieldMap& m, int64_t userId, PlayerData& out) {
        // 캐시 버전 필드가 없으면 무효한 캐시
        if (m.find("_v") == m.end()) return false;

        out.playerId = userId;
        out.nickname = GetStr(m, "nickname", "");
        out.credits = GetI64(m, "credits", 0);
        out.dia = GetI64(m, "dia", 0);
        out.level = GetI32(m, "level", 0);
        out.exp = GetI64(m, "exp", 0);
        out.lastCpsCalcTime = GetI64(m, "lastCpsCalcTime", 0);
        out.lastLogoutTime = GetI64(m, "lastLogoutTime", 0);

        // 하드웨어
        out.hardware.cpuLevel = GetI32(m, "cpuLevel", 1);
        out.hardware.ramLevel = GetI32(m, "ramLevel", 1);
        out.hardware.networkLevel = GetI32(m, "networkLevel", 1);

        // 악명
        out.infamyLevel = GetI32(m, "infamyLevel", 0);
        out.infamyPoints = GetI64(m, "infamyPoints", 0);

        // 메가코프
        out.megaCorp.currentStageId = GetI32(m, "mc_currentStageId", 7001);
        out.megaCorp.maxClearedId = GetI32(m, "mc_maxClearedId", 0);
        out.megaCorp.entryTime = GetI64(m, "mc_entryTime", 0);
        out.megaCorp.totalCreditPerSec = GetDbl(m, "mc_totalCreditPerSec", 0.0);
        out.megaCorp.lastRewardTime = GetI64(m, "mc_lastRewardTime", 0);

        // 일일 던전
        out.dailyDungeon.creditClearCount = GetI32(m, "dd_creditClears", 0);
        out.dailyDungeon.toolClearCount = GetI32(m, "dd_toolClears", 0);
        out.dailyDungeon.lastClearDate = GetStr(m, "dd_lastDate", "");

        // 컬렉션
        out.skills = DeserializeIntVec(GetStr(m, "skills", ""));
        out.ownedTools = DeserializeIntVec(GetStr(m, "ownedTools", ""));
        out.equippedTools = DeserializeIntVec(GetStr(m, "equippedTools", ""));
        out.completedAchievements = DeserializeIntVec(GetStr(m, "completedAchievements", ""));

        // 카운터
        out.counters = DeserializeCounters(GetStr(m, "counters", ""));

        // 크루
        out.crewId = GetI32(m, "crewId", 0);

        // 프로필
        out.iconId = GetI32(m, "iconId", 0);

        return true;
    }

    // ===== 유틸리티 (Save* 메서드에서 부분 업데이트 시 사용) =====

    static std::string SerializeIntVec(const std::vector<int>& vec) {
        std::string result;
        for (size_t i = 0; i < vec.size(); ++i) {
            if (i > 0) result += ',';
            result += std::to_string(vec[i]);
        }
        return result;
    }

    static std::vector<int> DeserializeIntVec(const std::string& str) {
        std::vector<int> result;
        if (str.empty()) return result;
        std::istringstream iss(str);
        std::string token;
        while (std::getline(iss, token, ',')) {
            try {
                result.push_back(std::stoi(token));
            } catch (...) {
            }
        }
        return result;
    }

    static std::string SerializeCounters(const std::vector<std::pair<std::string, int64_t>>& counters) {
        std::string result;
        for (size_t i = 0; i < counters.size(); ++i) {
            if (i > 0) result += '|';
            result += counters[i].first + "=" + std::to_string(counters[i].second);
        }
        return result;
    }

    static std::vector<std::pair<std::string, int64_t>> DeserializeCounters(const std::string& str) {
        std::vector<std::pair<std::string, int64_t>> result;
        if (str.empty()) return result;
        std::istringstream iss(str);
        std::string pair;
        while (std::getline(iss, pair, '|')) {
            auto eqPos = pair.find('=');
            if (eqPos == std::string::npos) continue;
            std::string key = pair.substr(0, eqPos);
            try {
                int64_t val = std::stoll(pair.substr(eqPos + 1));
                result.emplace_back(key, val);
            } catch (...) {
            }
        }
        return result;
    }

   private:
    static std::string GetStr(const FieldMap& m, const std::string& key, const std::string& def) {
        auto it = m.find(key);
        return (it != m.end()) ? it->second : def;
    }

    static int32_t GetI32(const FieldMap& m, const std::string& key, int32_t def) {
        auto it = m.find(key);
        if (it == m.end()) return def;
        try {
            return std::stoi(it->second);
        } catch (...) {
            return def;
        }
    }

    static int64_t GetI64(const FieldMap& m, const std::string& key, int64_t def) {
        auto it = m.find(key);
        if (it == m.end()) return def;
        try {
            return std::stoll(it->second);
        } catch (...) {
            return def;
        }
    }

    static double GetDbl(const FieldMap& m, const std::string& key, double def) {
        auto it = m.find(key);
        if (it == m.end()) return def;
        try {
            return std::stod(it->second);
        } catch (...) {
            return def;
        }
    }
};
