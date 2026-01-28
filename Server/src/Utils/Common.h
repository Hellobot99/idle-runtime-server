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

#pragma once
#include <string>

// 메가코프(보스/던전) 데이터
struct MegaCorpData {
    int id;               // ID (7001 ~)
    std::string name;     // 이름
    int tier;             // 티어
    std::string theme;    // 테마
    std::string desc;     // 설명
    int layer;            // 레이어
    double creditPerSec;  // 초당 크레딧 (보상)
    int64_t maxHp;        // 체력
    int64_t reward;       // 최초 클리어 보상
};

// 툴(아이템/스킬) 데이터
struct ToolData {
    int id;              // ID (3001 ~)
    std::string name;    // 툴명
    std::string effect;  // 효과 텍스트
    std::string method;  // 획득 방법
    int64_t price;       // 가격
    std::string grade;   // 등급
    std::string desc;    // 설명
};

// 경험치/레벨 데이터
struct ExpData {
    int level;                  // 레벨
    int64_t requiredExp;        // 해당 레벨로 올라가는데 필요한 경험치
    int64_t totalExp;           // 누적 경험치
    int64_t rewardCredit;       // 레벨업 보상 크레딧
    std::string unlockFeature;  // 언락되는 기능
};

// 스킬 트리 데이터
struct SkillTreeData {
    int id;              // 스킬 ID (5001 ~)
    std::string name;    // 스킬 이름
    std::string effect;  // 효과 타입 (CPU_ADD, CPU_MUL, RAM_ADD, RAM_MUL, NET_ADD, NET_MUL, START_LV_ADD)
    double value;        // 효과 값
    std::string desc;    // 설명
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