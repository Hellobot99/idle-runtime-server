#pragma once

#include <mysql_connection.h>
#include <cppconn/prepared_statement.h>

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>

/**
 * LogManager: 밸런스 모니터링을 위한 로그 관리 시스템
 *
 * 특징:
 * - 비동기 로그 처리 (게임 로직 블로킹 방지)
 * - 배치 처리 (성능 최적화)
 * - 조건부 로깅 (High/Medium/Low Priority)
 */
class LogManager {
   public:
    static LogManager& Instance();

    // 초기화 및 종료
    void Initialize(const std::string& dbUrl);
    void Stop();

    // ============================================================
    // 🔴 High Priority: 밸런스 검증용 로그
    // ============================================================

    /**
     * CPS 계산 로그 기록
     * 조건: 레벨업 시, 툴 장착/해제 시, 또는 주기적 스냅샷
     */
    void LogCPSCalculation(int64_t userId, int32_t playerLevel, double baseCps, double toolCpuEff, double toolRamEff,
                           double toolNetEff, double skillMultiplier, double finalCps,
                           const std::vector<int>& equippedTools);

    /**
     * 밸런스 경고 로그 기록 (캡 도달, 로그 스케일링 등)
     * 조건: 캡/스케일링이 실제로 적용되었을 때만
     */
    void LogBalanceWarning(int64_t userId, int32_t playerLevel, const std::string& warningType, double originalValue,
                           double cappedValue, const std::string& details = "");

    // ============================================================
    // 🟡 Medium Priority: 운영 모니터링용 로그
    // ============================================================

    /**
     * 레벨업 로그 기록
     * 조건: 레벨업 발생 시
     */
    void LogLevelUp(int64_t userId, int32_t oldLevel, int32_t newLevel, int64_t totalExp, int64_t creditsEarned,
                    int32_t timeSpentSeconds, double currentCps);

    /**
     * 툴 거래 로그 기록
     * 조건: 툴 구매 또는 드랍 시
     */
    void LogToolTransaction(int64_t userId, int32_t playerLevel, int32_t toolId, const std::string& toolGrade,
                            const std::string& transactionType,  // "BUY" or "DROP"
                            int64_t price = 0, const std::string& dropSource = "", int64_t creditsAfter = 0);

    /**
     * 메가코프 클리어 로그 기록
     * 조건: 메가코프 스테이지 클리어 시
     */
    void LogMegaCorpClear(int64_t userId, int32_t playerLevel, int32_t stageId, int32_t stageTier,
                          int32_t clearTimeSeconds, double playerDps, int64_t bossHp, int64_t rewardCredits,
                          double rewardCps);

    // ============================================================
    // 🟢 Low Priority: 디버깅/통계용 로그 (샘플링 권장)
    // ============================================================

    /**
     * 크레딧 추이 로그 기록
     * 조건: 주기적 스냅샷 (10분 ~ 1시간 간격 권장)
     */
    void LogCreditTracking(int64_t userId, int32_t playerLevel, int64_t totalCredits, int64_t creditsEarned1h,
                           double currentCps, double playtimeHours);

    // ============================================================
    // 유틸리티
    // ============================================================

    // 큐에 쌓인 로그 강제 플러시 (서버 종료 시)
    void Flush();

    // 통계 조회 (디버깅용)
    size_t GetPendingLogCount() const;

   private:
    LogManager() = default;
    ~LogManager();

    LogManager(const LogManager&) = delete;
    void operator=(const LogManager&) = delete;

    // 내부 작업 큐 관리
    void PushTask(std::function<void(sql::Connection*)> task);
    void WorkerLoop();

    // DB 연결 관리
    sql::Connection* GetConnection();

   private:
    bool running_ = false;
    std::string dbUrl_;

    // 워커 스레드 관련
    std::thread workerThread_;
    std::queue<std::function<void(sql::Connection*)>> taskQueue_;
    std::mutex queueMutex_;
    std::condition_variable queueCondition_;

    // DB 연결 (워커 스레드 전용)
    sql::Connection* workerConnection_ = nullptr;

    // 통계
    std::atomic<size_t> totalLogsProcessed_{0};
};
