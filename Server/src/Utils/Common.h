#pragma once
#include <string>
#include <vector>

// 성장 시스템 데이터 (Growth System PDF 반영)
struct HardwareInfo {
    int cpuLevel = 0;
    int ramLevel = 0;
    int networkLevel = 0;
};

// 유저 전체 정보
struct PlayerData {
    int64_t playerId;
    std::string nickname;
    int64_t credits;
    HardwareInfo hardware;
    int currentMegaCorpTier;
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
    std::vector<uint64_t> memberIds;  // 크루에 속한 모든 멤버 ID
};