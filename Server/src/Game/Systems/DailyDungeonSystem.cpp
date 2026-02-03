#include "DailyDungeonSystem.h"

#include <chrono>
#include <ctime>
#include <iostream>
#include <random>

#include "../DataManager.h"
#include "../Object/User.h"
#include "../../Logging/LogManager.h"
#include "../../Persistence/PersistenceManager.h"
#include "EconomySystem.h"

// ============================================================
// 유틸리티
// ============================================================

std::string DailyDungeonSystem::GetTodayDateKST() {
    // UTC + 9시간 = KST
    auto now = std::chrono::system_clock::now();
    auto timeT = std::chrono::system_clock::to_time_t(now);
    timeT += 9 * 3600;  // KST 보정
    std::tm tm{};
    gmtime_r(&timeT, &tm);

    char buf[11];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tm);
    return std::string(buf);
}

double DailyDungeonSystem::GetDifficultyMultiplier(int32_t difficulty) {
    switch (difficulty) {
        case DIFF_EASY:    return 1.0;
        case DIFF_NORMAL:  return 1.5;
        case DIFF_HARD:    return 2.5;
        case DIFF_EXTREME: return 5.0;
        default:           return 1.0;
    }
}

// ============================================================
// 일일 리셋 체크
// ============================================================

void DailyDungeonSystem::CheckAndResetDaily(std::shared_ptr<User> user) {
    std::string today = GetTodayDateKST();
    if (user->GetLastDungeonDate() != today) {
        user->SetDailyCreditClears(0);
        user->SetDailyToolClears(0);
        user->SetLastDungeonDate(today);
    }
}

// ============================================================
// 남은 클리어 횟수
// ============================================================

int32_t DailyDungeonSystem::GetRemainingClears(std::shared_ptr<User> user, int32_t dungeonType) {
    CheckAndResetDaily(user);
    int32_t used = (dungeonType == DUNGEON_CREDIT)
                       ? user->GetDailyCreditClears()
                       : user->GetDailyToolClears();
    return MAX_DAILY_CLEARS - used;
}

// ============================================================
// 던전 입장
// ============================================================

DailyDungeonSystem::EnterResult DailyDungeonSystem::EnterDungeon(
    std::shared_ptr<User> user, int32_t dungeonType, int32_t difficulty) {

    EnterResult result;
    CheckAndResetDaily(user);

    // 타입 검증
    if (dungeonType != DUNGEON_CREDIT && dungeonType != DUNGEON_TOOL) {
        result.message = "잘못된 던전 타입입니다.";
        return result;
    }

    // 난이도 검증
    if (difficulty < DIFF_EASY || difficulty > DIFF_EXTREME) {
        result.message = "잘못된 난이도입니다.";
        return result;
    }

    // 이미 던전 진행 중
    if (user->IsInDailyDungeon()) {
        result.message = "이미 던전을 진행 중입니다.";
        return result;
    }

    // 남은 횟수 체크
    int32_t remaining = GetRemainingClears(user, dungeonType);
    if (remaining <= 0) {
        result.message = "오늘 클리어 횟수를 모두 소진했습니다.";
        return result;
    }

    // 입장 처리
    user->SetInDailyDungeon(true);
    user->SetDailyDungeonType(dungeonType);
    user->SetDailyDungeonDifficulty(difficulty);

    result.success = true;
    result.message = "던전에 입장했습니다.";
    return result;
}

// ============================================================
// 던전 클리어
// ============================================================

DailyDungeonSystem::ClearResult DailyDungeonSystem::ClearDungeon(
    std::shared_ptr<User> user, int32_t dungeonType, int32_t difficulty) {

    ClearResult result;
    result.dungeonType = dungeonType;
    result.difficulty = difficulty;

    // 입장 상태 검증
    if (!user->IsInDailyDungeon()) {
        result.message = "던전에 입장하지 않았습니다.";
        return result;
    }

    // 타입/난이도 일치 검증
    if (user->GetDailyDungeonType() != dungeonType ||
        user->GetDailyDungeonDifficulty() != difficulty) {
        result.message = "진행 중인 던전 정보와 일치하지 않습니다.";
        return result;
    }

    // 던전 종료 처리
    user->SetInDailyDungeon(false);

    // 클리어 횟수 증가
    std::string today = GetTodayDateKST();
    int32_t newCount = 0;

    if (dungeonType == DUNGEON_CREDIT) {
        user->AddDailyCreditClear();
        newCount = user->GetDailyCreditClears();
    } else {
        user->AddDailyToolClear();
        newCount = user->GetDailyToolClears();
    }

    user->SetLastDungeonDate(today);

    // === 보상 계산 ===
    int64_t userId = user->GetPlayerId();

    if (dungeonType == DUNGEON_CREDIT) {
        // 크레딧 던전: level * BASE * 난이도배율
        double multiplier = GetDifficultyMultiplier(difficulty);
        int64_t reward = static_cast<int64_t>(user->GetLevel() * BASE_CREDIT_PER_LEVEL * multiplier);
        if (economySystem_) economySystem_->EarnMoney(user, reward);
        result.rewardCredit = reward;

        // DB 저장
        PersistenceManager::Instance().SaveUserCredits(userId, user->GetCredits());
    } else {
        // 툴 던전: 확률 기반 툴 드랍
        int droppedToolId = RollToolDrop(user, difficulty);
        if (droppedToolId > 0) {
            user->AddOwnedTool(droppedToolId);
            result.rewardTools.push_back(droppedToolId);

            // DB 저장
            PersistenceManager::Instance().AddUserTool(userId, droppedToolId);

            // [밸런스 로그] 툴 드랍 기록
            const ToolData* toolData = DataManager::Instance().GetTool(droppedToolId);
            if (toolData) {
                LogManager::Instance().LogToolTransaction(userId, user->GetLevel(), droppedToolId, toolData->grade,
                                                          "DROP", 0, "DAILY_DUNGEON", user->GetCredits());
            }
        }
    }

    // 클리어 횟수 DB 저장
    PersistenceManager::Instance().SaveDailyDungeonClear(userId, dungeonType, newCount, today);

    result.success = true;
    result.remainingClears = MAX_DAILY_CLEARS - newCount;
    result.message = "던전 클리어!";

    return result;
}

// ============================================================
// 툴 드랍 로직
// ============================================================

int DailyDungeonSystem::RollToolDrop(std::shared_ptr<User> user, int32_t difficulty) {
    // 난이도별 등급 확률 (합계 100)
    // 등급: 일반, 희귀, 영웅, 전설
    struct DropRate {
        int common;
        int rare;
        int hero;
        int legendary;
    };

    // 기본 확률 + 던전 보정 (희귀 +30%, 영웅 +15%, 극악 시 전설 추가)
    static const DropRate rates[] = {
        {60, 25, 12, 3},   // EASY
        {45, 30, 18, 7},   // NORMAL
        {30, 33, 25, 12},  // HARD
        {15, 30, 30, 25},  // EXTREME
    };

    int idx = (difficulty >= 0 && difficulty <= 3) ? difficulty : 0;
    const auto& rate = rates[idx];

    // 등급 결정
    static thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(1, 100);
    int roll = dist(rng);

    std::string targetGrade;
    if (roll <= rate.legendary) {
        targetGrade = "\xEC\xA0\x84\xEC\x84\xA4";  // 전설
    } else if (roll <= rate.legendary + rate.hero) {
        targetGrade = "\xEC\x98\x81\xEC\x9B\x85";  // 영웅
    } else if (roll <= rate.legendary + rate.hero + rate.rare) {
        targetGrade = "\xED\x9D\xAC\xEA\xB7\x80";  // 희귀
    } else {
        targetGrade = "\xEC\x9D\xBC\xEB\xB0\x98";  // 일반
    }

    // 해당 등급 + 드랍 가능 + 미보유 툴 수집
    const auto& allTools = DataManager::Instance().GetAllTools();
    std::vector<int> candidates;

    for (const auto& [id, tool] : allTools) {
        if (tool.grade == targetGrade && tool.method != "\xEC\x83\x81\xEC\xA0\x90") {  // method != 상점
            if (!user->HasTool(id)) {
                candidates.push_back(id);
            }
        }
    }

    // 해당 등급에 미보유 툴이 없으면 등급 하향
    if (candidates.empty()) {
        // 모든 드랍 가능 미보유 툴에서 선택
        for (const auto& [id, tool] : allTools) {
            if (tool.method != "\xEC\x83\x81\xEC\xA0\x90" && !user->HasTool(id)) {
                candidates.push_back(id);
            }
        }
    }

    if (candidates.empty()) {
        // 모든 드랍 가능 툴을 이미 보유 → 보상 없음 (크레딧 대체 가능)
        return 0;
    }

    std::uniform_int_distribution<int> toolDist(0, static_cast<int>(candidates.size()) - 1);
    return candidates[toolDist(rng)];
}
