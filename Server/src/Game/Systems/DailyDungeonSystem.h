#pragma once
#include <memory>
#include <string>
#include <vector>

class User;

class DailyDungeonSystem {
   public:
    // 던전 타입
    static constexpr int32_t DUNGEON_CREDIT = 0;
    static constexpr int32_t DUNGEON_TOOL = 1;

    // 난이도
    static constexpr int32_t DIFF_EASY = 0;
    static constexpr int32_t DIFF_NORMAL = 1;
    static constexpr int32_t DIFF_HARD = 2;
    static constexpr int32_t DIFF_EXTREME = 3;

    // 제한
    static constexpr int32_t MAX_DAILY_CLEARS = 3;

    // 크레딧 보상: level * BASE_CREDIT * 난이도배율
    static constexpr int64_t BASE_CREDIT_PER_LEVEL = 100;

    // === 결과 구조체 ===

    struct EnterResult {
        bool success = false;
        std::string message;
    };

    struct ClearResult {
        bool success = false;
        int32_t dungeonType = 0;
        int32_t difficulty = 0;
        int64_t rewardCredit = 0;
        std::vector<int> rewardTools;
        int32_t remainingClears = 0;
        std::string message;
    };

    // === 공개 메서드 ===

    // 날짜가 바뀌었으면 자동 리셋
    void CheckAndResetDaily(std::shared_ptr<User> user);

    // 던전 입장
    EnterResult EnterDungeon(std::shared_ptr<User> user, int32_t dungeonType, int32_t difficulty);

    // 던전 클리어 (보상 지급)
    ClearResult ClearDungeon(std::shared_ptr<User> user, int32_t dungeonType, int32_t difficulty);

    // 남은 클리어 횟수 조회
    int32_t GetRemainingClears(std::shared_ptr<User> user, int32_t dungeonType);

   private:
    // 오늘 날짜 (KST, YYYY-MM-DD)
    static std::string GetTodayDateKST();

    // 난이도별 크레딧 배율
    static double GetDifficultyMultiplier(int32_t difficulty);

    // 툴 드랍 (등급 확률 기반)
    int RollToolDrop(std::shared_ptr<User> user, int32_t difficulty);
};
