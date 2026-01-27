#pragma once
#include <cstdint>
#include <string>
#include <vector>

// 성장 시스템 데이터
struct HardwareInfo {
    int cpuLevel = 1;
    int ramLevel = 1;
    int networkLevel = 1;
};

// 유저 전체 정보 (DB 스키마와 일치시킴)
struct PlayerData {
    int64_t playerId;
    std::string nickname;

    // [수정] 재화 및 성장 정보
    int64_t credits = 0;  // credits
    int64_t dia = 0;      // 다이아
    int32_t level = 1;    // 플레이어 레벨
    int64_t exp = 0;      // 경험치

    HardwareInfo hardware;
    int currentMegaCorpTier = 0;
};

// 로그 데이터
struct ChatLog {
    int64_t sessionId;
    int roomId;
    std::string nickname;
    std::string message;
    int64_t timestamp;
};

// 크루 데이터
struct CrewData {
    int32_t crewId;
    std::string name;
    uint64_t leaderId;
    std::string notice;
    std::vector<uint64_t> memberIds;
};