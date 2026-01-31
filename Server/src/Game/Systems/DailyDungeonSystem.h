#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class User;
class EconomySystem;

class DailyDungeonSystem {
   public:
    DailyDungeonSystem() = default;
    ~DailyDungeonSystem() = default;

    void SetEconomySystem(EconomySystem* eco) { economySystem_ = eco; }

    // 던전 타입
    static constexpr int32_t DUNGEON_CREDIT = 1;  // 크레딧 던전
    static constexpr int32_t DUNGEON_TOOL = 2;    // 툴 던전

    // 난이도
    static constexpr int32_t DIFF_EASY = 0;
    static constexpr int32_t DIFF_NORMAL = 1;
    static constexpr int32_t DIFF_HARD = 2;
    static constexpr int32_t DIFF_EXTREME = 3;

    // 던전 입장 결과
    struct EnterResult {
        bool success = false;
        std::string message;
    };

    // 던전 클리어 결과
    struct ClearResult {
        bool success = false;
        int32_t dungeonType = 0;
        int32_t difficulty = 0;
        int64_t rewardCredit = 0;
        std::vector<int> rewardTools;
        int32_t remainingClears = 0;
        std::string message;
    };

    // 던전 입장
    EnterResult EnterDungeon(std::shared_ptr<User> user, int32_t dungeonType, int32_t difficulty);

    // 던전 클리어
    ClearResult ClearDungeon(std::shared_ptr<User> user, int32_t dungeonType, int32_t difficulty);

    // 남은 클리어 횟수 조회
    int32_t GetRemainingClears(std::shared_ptr<User> user, int32_t dungeonType);

    // 일일 리셋 체크 (외부에서도 사용 가능)
    void CheckAndResetDaily(std::shared_ptr<User> user);

    // 상수
    static constexpr int32_t MAX_DAILY_CLEARS = 3;
    static constexpr int64_t BASE_CREDIT_PER_LEVEL = 100;

   private:
    EconomySystem* economySystem_ = nullptr;

    // 유틸리티
    std::string GetTodayDateKST();
    double GetDifficultyMultiplier(int32_t difficulty);

    // 툴 드랍 로직
    int RollToolDrop(std::shared_ptr<User> user, int32_t difficulty);
};
