#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// 성장 시스템 데이터
struct HardwareInfo {
    int cpuLevel = 1;
    int ramLevel = 1;
    int networkLevel = 1;
};

// 메가코프 진행 정보
struct MegaCorpProgress {
    int32_t currentStageId = 7001;   // 현재 도전 가능한 스테이지
    int32_t maxClearedId = 0;        // 최고 클리어 스테이지 (0 = 아직 클리어 없음)
    int64_t entryTime = 0;           // 입장 시간 (Unix timestamp, 0 = 미입장)
    double totalCreditPerSec = 0.0;  // 점령 보상 합계 (초당 크레딧)
    int64_t lastRewardTime = 0;      // 마지막 점령 보상 수령 시간
};

// 일일 던전 진행 정보
struct DailyDungeonProgress {
    int32_t creditClearCount = 0;  // 크레딧 던전 오늘 클리어 횟수
    int32_t toolClearCount = 0;    // 툴 던전 오늘 클리어 횟수
    std::string lastClearDate;     // 마지막 클리어 날짜 (YYYY-MM-DD KST)
};

// 유저 전체 정보 (DB 스키마와 일치시킴)
struct PlayerData {
    int64_t playerId;
    std::string nickname;

    // [수정] 재화 및 성장 정보
    int64_t credits = 0;          // credits
    int64_t dia = 0;              // 다이아
    int32_t level = 0;            // 플레이어 레벨 (0 = 튜토리얼 미완료)
    int64_t exp = 0;              // 경험치
    int64_t lastCpsCalcTime = 0;  // CPS 마지막 계산 시각 (milliseconds)
    int64_t lastLogoutTime = 0;   // 마지막 로그아웃 시각 (seconds, Unix timestamp)

    HardwareInfo hardware;
    MegaCorpProgress megaCorp;  // 메가코프 진행 정보

    // 툴 시스템
    std::vector<int> ownedTools;     // 보유 툴 ID 목록
    std::vector<int> equippedTools;  // 장착 툴 ID 목록 (슬롯 순서)

    // 악명 시스템
    int32_t infamyLevel = 0;   // 악명 레벨 (신분 세탁 횟수)
    int64_t infamyPoints = 0;  // 악명 포인트
    std::vector<int> skills;   // 보유 악명 스킬 ID 목록

    // 일일 던전
    DailyDungeonProgress dailyDungeon;

    // 업적 시스템
    std::vector<int> completedAchievements;                 // 완료된 업적 ID 목록
    std::vector<std::pair<std::string, int64_t>> counters;  // 범용 카운터

    // 크루
    int32_t crewId = 0;

    // 프로필
    int32_t iconId = 0;
};

struct LoginCacheEntry {
    int64_t userId;
    std::string nickname;
    int32_t crewId;
};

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

// 툴 효과 타입
enum class ToolEffectType {
    NONE = 0,

    // 클릭 관련
    CLICK_DMG_PER,   // 수동 클릭 데미지 %
    DMG_CLICK_PER,   // 수동 클릭 데미지 % (별도 카테고리)
    AUTO_CLICK_CPS,  // 초당 자동 클릭

    // 하드웨어 효율
    HW_CPU_EFFICIENCY,  // CPU 성능 %
    HW_RAM_EFFICIENCY,  // RAM 성능 %
    HW_NET_EFFICIENCY,  // Network 성능 %
    HW_ALL_EFFICIENCY,  // 전체 하드웨어 성능 %
    HW_CPU_RAM_DUAL,    // CPU+RAM 동시 %
    HW_CPU_NET_DUAL,    // CPU+Network 동시 %

    // 하드웨어 레벨 보너스
    HW_CPU_LEVEL_ADD,  // CPU 레벨 +N
    HW_RAM_LEVEL_ADD,  // RAM 레벨 +N
    HW_NET_LEVEL_ADD,  // Network 레벨 +N

    // 데미지 계열
    DMG_PER,              // 전체 데미지 %
    DMG_BOSS_PER,         // 보스 데미지 %
    DMG_SECTOR_BIO,       // 바이오 섹터 데미지 %
    DMG_SECTOR_FINANCE,   // 금융 섹터 데미지 %
    DMG_SECTOR_MILITARY,  // 군사 섹터 데미지 %
    DMG_SECTOR_INDUSTRY,  // 공업 섹터 데미지 %
    DMG_SECTOR_ALL,       // 모든 섹터 데미지 %

    // 수입 계열
    INCOME_CREDIT_PER,  // 크레딧 획득량 %
    INCOME_EXP_PER,     // 경험치 획득량 %
    INCOME_ALL_PER,     // 크레딧+경험치 %

    // 보상 계열
    REWARD_OFFLINE_EFFICIENCY,  // 오프라인 보상 %
    REWARD_BOSS_CREDIT_PER,     // 보스 처치 크레딧 %

    // 보스전 특수
    BATTLE_BOSS_TIME_ADD,  // 보스전 시간 +N초
    BOSS_MAX_HP_MINUS,     // 보스 체력 -N%

    // 유틸리티
    MAX_TOOL_SLOT_ADD,   // 툴 슬롯 +N
    SYNERGY_TOOL_BOOST,  // 장착된 다른 툴 효과 +N%
    STAT_ALL_BOOST,      // 모든 능력치 +N%
};

// 문자열 → ToolEffectType 변환
inline ToolEffectType ParseToolEffectType(const std::string& str) {
    if (str == "CLICK_DMG_PER") return ToolEffectType::CLICK_DMG_PER;
    if (str == "DMG_CLICK_PER") return ToolEffectType::DMG_CLICK_PER;
    if (str == "AUTO_CLICK_CPS") return ToolEffectType::AUTO_CLICK_CPS;
    if (str == "HW_CPU_EFFICIENCY") return ToolEffectType::HW_CPU_EFFICIENCY;
    if (str == "HW_RAM_EFFICIENCY") return ToolEffectType::HW_RAM_EFFICIENCY;
    if (str == "HW_NET_EFFICIENCY") return ToolEffectType::HW_NET_EFFICIENCY;
    if (str == "HW_ALL_EFFICIENCY") return ToolEffectType::HW_ALL_EFFICIENCY;
    if (str == "HW_CPU_RAM_DUAL") return ToolEffectType::HW_CPU_RAM_DUAL;
    if (str == "HW_CPU_NET_DUAL") return ToolEffectType::HW_CPU_NET_DUAL;
    if (str == "HW_CPU_LEVEL_ADD") return ToolEffectType::HW_CPU_LEVEL_ADD;
    if (str == "HW_RAM_LEVEL_ADD") return ToolEffectType::HW_RAM_LEVEL_ADD;
    if (str == "HW_NET_LEVEL_ADD") return ToolEffectType::HW_NET_LEVEL_ADD;
    if (str == "DMG_PER") return ToolEffectType::DMG_PER;
    if (str == "DMG_BOSS_PER") return ToolEffectType::DMG_BOSS_PER;
    if (str == "DMG_SECTOR_BIO") return ToolEffectType::DMG_SECTOR_BIO;
    if (str == "DMG_SECTOR_FINANCE") return ToolEffectType::DMG_SECTOR_FINANCE;
    if (str == "DMG_SECTOR_MILITARY") return ToolEffectType::DMG_SECTOR_MILITARY;
    if (str == "DMG_SECTOR_INDUSTRY") return ToolEffectType::DMG_SECTOR_INDUSTRY;
    if (str == "DMG_SECTOR_ALL") return ToolEffectType::DMG_SECTOR_ALL;
    if (str == "INCOME_CREDIT_PER") return ToolEffectType::INCOME_CREDIT_PER;
    if (str == "CREDIT_BONUS") return ToolEffectType::INCOME_CREDIT_PER;  // 별칭
    if (str == "INCOME_EXP_PER") return ToolEffectType::INCOME_EXP_PER;
    if (str == "INCOME_ALL_PER") return ToolEffectType::INCOME_ALL_PER;
    if (str == "REWARD_OFFLINE_EFFICIENCY") return ToolEffectType::REWARD_OFFLINE_EFFICIENCY;
    if (str == "REWARD_BOSS_CREDIT_PER") return ToolEffectType::REWARD_BOSS_CREDIT_PER;
    if (str == "BATTLE_BOSS_TIME_ADD") return ToolEffectType::BATTLE_BOSS_TIME_ADD;
    if (str == "BOSS_MAX_HP_MINUS") return ToolEffectType::BOSS_MAX_HP_MINUS;
    if (str == "MAX_TOOL_SLOT_ADD") return ToolEffectType::MAX_TOOL_SLOT_ADD;
    if (str == "SYNERGY_TOOL_BOOST") return ToolEffectType::SYNERGY_TOOL_BOOST;
    if (str == "STAT_ALL_BOOST") return ToolEffectType::STAT_ALL_BOOST;
    return ToolEffectType::NONE;
}

// 효과 값 문자열 파싱 ("+10%"→0.10, "+5초"→5.0, "1"→1.0, "-10%"→-0.10)
inline double ParseToolEffectValue(const std::string& str) {
    std::string s = str;
    // '+' 제거
    if (!s.empty() && s[0] == '+') s = s.substr(1);

    // '%' 처리 → 퍼센트를 소수로
    size_t pctPos = s.find('%');
    if (pctPos != std::string::npos) {
        s = s.substr(0, pctPos);
        try {
            return std::stod(s) / 100.0;
        } catch (...) {
            return 0.0;
        }
    }

    // '초' 제거 (시간값)
    // UTF-8: 초 = 0xEC 0xB4 0x88
    size_t secPos = s.find("\xEC\xB4\x88");
    if (secPos != std::string::npos) {
        s = s.substr(0, secPos);
        try {
            return std::stod(s);
        } catch (...) {
            return 0.0;
        }
    }

    // 순수 숫자
    try {
        return std::stod(s);
    } catch (...) {
        return 0.0;
    }
}

// 툴(아이템/장비) 데이터
struct ToolData {
    int id;                     // ID (3001 ~)
    std::string name;           // 툴명
    std::string effectDesc;     // 효과 설명 텍스트 (UI용)
    ToolEffectType effectType;  // 효과 타입 (코드)
    double effectValue;         // 효과 수치 (퍼센트는 0.1 = 10%)
    std::string method;         // 획득 방법 (상점/드랍/히든)
    int64_t price;              // 가격
    std::string grade;          // 등급 (일반/희귀/영웅/전설)
    std::string desc;           // 설명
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
    int64_t cost = 1;    // 스킬 구매 비용 (악명 포인트)
};

// 업적 데이터
struct AchievementData {
    int id;                    // 업적 ID (6001~)
    std::string name;          // 업적 이름
    std::string description;   // 설명
    std::string eventTrigger;  // 트리거 이벤트 (ON_LOGIN, ON_UPGRADE_HW 등)
    std::string checkKey;      // 체크 키 (CPU_LEVEL, TOTAL_CREDIT 등)
    double targetValue;        // 달성 목표값
    std::string rewardType;    // 보상 타입 (CREDIT, GEM, TITLE)
    int64_t rewardValue;       // 보상 수량
};

// 일일 던전 데이터 (데이터 시트)
struct DailyDungeonData {
    int id;
    int32_t dungeonType;    // 1=크레딧, 2=툴
    int32_t difficulty;     // 0~3
    int64_t threatLevel;    // 입장 최소 위협도
    int64_t creditReward;   // 크레딧 던전 기본 보상 (레벨 곱)
    int toolDropCommon;     // 일반 드랍 확률
    int toolDropRare;       // 희귀 드랍 확률
    int toolDropHero;       // 영웅 드랍 확률
    int toolDropLegendary;  // 전설 드랍 확률
};

// CPS 부스트 구매 데이터
struct DialogData {
    int32_t id;              // 고유 ID (9001~)
    std::string eventName;   // 이벤트 이름 (tutorial, ending, format ...)
};

struct CpsBoostData {
    int32_t id;              // 고유 ID (8001~)
    std::string label;       // 표시 이름 (예: "6시간")
    int32_t hours;           // 기준 시간
    int32_t diaCost;         // 다이아 소모량
    int32_t bonusPercent;    // 보너스 % (실제 수령 = hours × (1 + bonusPercent/100))
    std::string description; // 설명 텍스트
};

// 월드 이벤트 데이터
struct WorldEventData {
    int32_t eventType;              // 이벤트 타입 (0, 1, 2, ...)
    std::string name;               // 이벤트 이름
    std::string description;        // 설명
    double creditMultiplier = 1.0;  // 크레딧 배율
    int32_t minDuration = 600;      // 최소 지속 시간 (초)
    int32_t maxDuration = 1200;     // 최대 지속 시간 (초)
    int32_t weight = 1;             // 발생 가중치 (확률)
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
struct PendingRequestData {
    uint64_t playerId;
    std::string nickname;
    int32_t level = 0;
    int32_t infamyLevel = 0;
};

struct CrewMemberData {
    uint64_t playerId;
    std::string nickname;
    int32_t level = 0;
    int32_t infamyLevel = 0;
    int32_t role = 1;  // CrewRole
};

struct CrewData {
    int32_t crewId;
    std::string name;
    uint64_t leaderId;
    std::string leaderName;
    std::string notice;
    std::vector<CrewMemberData> members;
    std::vector<PendingRequestData> pendingRequests;
    int32_t crewLevel = 1;
    int64_t crewExp = 0;
    int64_t totalDonations = 0;
};

inline size_t Utf8Length(const std::string& str) {
    size_t count = 0;
    for (unsigned char c : str) {
        if ((c & 0xC0) != 0x80) count++;
    }
    return count;
}