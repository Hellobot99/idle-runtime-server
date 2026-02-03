#include "LogManager.h"

#include <cppconn/driver.h>
#include <cppconn/exception.h>
#include <iostream>
#include <sstream>

#include "../Persistence/DBConnectionPool.h"

LogManager& LogManager::Instance() {
    static LogManager instance;
    return instance;
}

LogManager::~LogManager() {
    Stop();
}

void LogManager::Initialize(const std::string& dbUrl) {
    dbUrl_ = dbUrl;

    // 워커 스레드 시작
    running_ = true;
    workerThread_ = std::thread(&LogManager::WorkerLoop, this);

    std::cout << "[LogManager] Initialized (Balance Monitoring Enabled)" << std::endl;
}

void LogManager::Stop() {
    if (!running_) return;

    running_ = false;
    queueCondition_.notify_all();

    if (workerThread_.joinable()) {
        workerThread_.join();
    }

    std::cout << "[LogManager] Stopped (Total Logs Processed: " << totalLogsProcessed_ << ")" << std::endl;
}

void LogManager::Flush() {
    // 큐가 빌 때까지 대기 (서버 종료 시 호출)
    while (GetPendingLogCount() > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

size_t LogManager::GetPendingLogCount() const {
    std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(queueMutex_));
    return taskQueue_.size();
}

// ============================================================
// 🔴 High Priority: 밸런스 검증용 로그
// ============================================================

void LogManager::LogCPSCalculation(int64_t userId, int32_t playerLevel, double baseCps, double toolCpuEff,
                                   double toolRamEff, double toolNetEff, double skillMultiplier, double finalCps,
                                   const std::vector<int>& equippedTools) {
    PushTask([=](sql::Connection* con) {
        try {
            // JSON 배열 생성 (equipped_tools)
            std::stringstream toolsJson;
            toolsJson << "[";
            for (size_t i = 0; i < equippedTools.size(); ++i) {
                if (i > 0) toolsJson << ",";
                toolsJson << equippedTools[i];
            }
            toolsJson << "]";

            std::unique_ptr<sql::PreparedStatement> stmt(con->prepareStatement(
                "INSERT INTO balance_cps_log "
                "(user_id, player_level, base_cps, tool_cpu_eff, tool_ram_eff, tool_net_eff, skill_multiplier, "
                "final_cps, equipped_tools) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)"));

            stmt->setInt64(1, userId);
            stmt->setInt(2, playerLevel);
            stmt->setDouble(3, baseCps);
            stmt->setDouble(4, toolCpuEff);
            stmt->setDouble(5, toolRamEff);
            stmt->setDouble(6, toolNetEff);
            stmt->setDouble(7, skillMultiplier);
            stmt->setDouble(8, finalCps);
            stmt->setString(9, toolsJson.str());

            stmt->executeUpdate();
        } catch (sql::SQLException& e) {
            std::cerr << "[LogManager] CPS Log Error: " << e.what() << std::endl;
        }
    });
}

void LogManager::LogBalanceWarning(int64_t userId, int32_t playerLevel, const std::string& warningType,
                                   double originalValue, double cappedValue, const std::string& details) {
    PushTask([=](sql::Connection* con) {
        try {
            std::unique_ptr<sql::PreparedStatement> stmt(con->prepareStatement(
                "INSERT INTO balance_warning_log "
                "(user_id, player_level, warning_type, original_value, capped_value, details) "
                "VALUES (?, ?, ?, ?, ?, ?)"));

            stmt->setInt64(1, userId);
            stmt->setInt(2, playerLevel);
            stmt->setString(3, warningType);
            stmt->setDouble(4, originalValue);
            stmt->setDouble(5, cappedValue);
            stmt->setString(6, details);

            stmt->executeUpdate();
        } catch (sql::SQLException& e) {
            std::cerr << "[LogManager] Balance Warning Log Error: " << e.what() << std::endl;
        }
    });
}

// ============================================================
// 🟡 Medium Priority: 운영 모니터링용 로그
// ============================================================

void LogManager::LogLevelUp(int64_t userId, int32_t oldLevel, int32_t newLevel, int64_t totalExp,
                            int64_t creditsEarned, int32_t timeSpentSeconds, double currentCps) {
    PushTask([=](sql::Connection* con) {
        try {
            std::unique_ptr<sql::PreparedStatement> stmt(con->prepareStatement(
                "INSERT INTO player_levelup_log "
                "(user_id, old_level, new_level, total_exp, credits_earned, time_spent_seconds, current_cps) "
                "VALUES (?, ?, ?, ?, ?, ?, ?)"));

            stmt->setInt64(1, userId);
            stmt->setInt(2, oldLevel);
            stmt->setInt(3, newLevel);
            stmt->setInt64(4, totalExp);
            stmt->setInt64(5, creditsEarned);
            stmt->setInt(6, timeSpentSeconds);
            stmt->setDouble(7, currentCps);

            stmt->executeUpdate();
        } catch (sql::SQLException& e) {
            std::cerr << "[LogManager] LevelUp Log Error: " << e.what() << std::endl;
        }
    });
}

void LogManager::LogToolTransaction(int64_t userId, int32_t playerLevel, int32_t toolId,
                                    const std::string& toolGrade, const std::string& transactionType, int64_t price,
                                    const std::string& dropSource, int64_t creditsAfter) {
    PushTask([=](sql::Connection* con) {
        try {
            std::unique_ptr<sql::PreparedStatement> stmt(con->prepareStatement(
                "INSERT INTO tool_transaction_log "
                "(user_id, player_level, tool_id, tool_grade, transaction_type, price, drop_source, "
                "user_credits_after) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));

            stmt->setInt64(1, userId);
            stmt->setInt(2, playerLevel);
            stmt->setInt(3, toolId);
            stmt->setString(4, toolGrade);
            stmt->setString(5, transactionType);

            if (price > 0) {
                stmt->setInt64(6, price);
            } else {
                stmt->setNull(6, sql::DataType::BIGINT);
            }

            if (!dropSource.empty()) {
                stmt->setString(7, dropSource);
            } else {
                stmt->setNull(7, sql::DataType::VARCHAR);
            }

            if (creditsAfter > 0) {
                stmt->setInt64(8, creditsAfter);
            } else {
                stmt->setNull(8, sql::DataType::BIGINT);
            }

            stmt->executeUpdate();
        } catch (sql::SQLException& e) {
            std::cerr << "[LogManager] Tool Transaction Log Error: " << e.what() << std::endl;
        }
    });
}

void LogManager::LogMegaCorpClear(int64_t userId, int32_t playerLevel, int32_t stageId, int32_t stageTier,
                                  int32_t clearTimeSeconds, double playerDps, int64_t bossHp, int64_t rewardCredits,
                                  double rewardCps) {
    PushTask([=](sql::Connection* con) {
        try {
            std::unique_ptr<sql::PreparedStatement> stmt(con->prepareStatement(
                "INSERT INTO megacorp_clear_log "
                "(user_id, player_level, stage_id, stage_tier, clear_time_seconds, player_dps, boss_hp, "
                "reward_credits, reward_cps) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)"));

            stmt->setInt64(1, userId);
            stmt->setInt(2, playerLevel);
            stmt->setInt(3, stageId);
            stmt->setInt(4, stageTier);
            stmt->setInt(5, clearTimeSeconds);
            stmt->setDouble(6, playerDps);
            stmt->setInt64(7, bossHp);
            stmt->setInt64(8, rewardCredits);
            stmt->setDouble(9, rewardCps);

            stmt->executeUpdate();
        } catch (sql::SQLException& e) {
            std::cerr << "[LogManager] MegaCorp Clear Log Error: " << e.what() << std::endl;
        }
    });
}

// ============================================================
// 🟢 Low Priority: 디버깅/통계용 로그
// ============================================================

void LogManager::LogCreditTracking(int64_t userId, int32_t playerLevel, int64_t totalCredits, int64_t creditsEarned1h,
                                   double currentCps, double playtimeHours) {
    PushTask([=](sql::Connection* con) {
        try {
            std::unique_ptr<sql::PreparedStatement> stmt(con->prepareStatement(
                "INSERT INTO credit_tracking_log "
                "(user_id, player_level, total_credits, credits_earned_1h, current_cps, playtime_hours) "
                "VALUES (?, ?, ?, ?, ?, ?)"));

            stmt->setInt64(1, userId);
            stmt->setInt(2, playerLevel);
            stmt->setInt64(3, totalCredits);

            if (creditsEarned1h > 0) {
                stmt->setInt64(4, creditsEarned1h);
            } else {
                stmt->setNull(4, sql::DataType::BIGINT);
            }

            stmt->setDouble(5, currentCps);

            if (playtimeHours > 0.0) {
                stmt->setDouble(6, playtimeHours);
            } else {
                stmt->setNull(6, sql::DataType::DOUBLE);
            }

            stmt->executeUpdate();
        } catch (sql::SQLException& e) {
            std::cerr << "[LogManager] Credit Tracking Log Error: " << e.what() << std::endl;
        }
    });
}

// ============================================================
// 내부 구현
// ============================================================

void LogManager::PushTask(std::function<void(sql::Connection*)> task) {
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        taskQueue_.push(std::move(task));
    }
    queueCondition_.notify_one();
}

void LogManager::WorkerLoop() {
    while (running_) {
        std::function<void(sql::Connection*)> task;
        {
            std::unique_lock<std::mutex> lock(queueMutex_);
            queueCondition_.wait(lock, [this] { return !taskQueue_.empty() || !running_; });

            if (!running_ && taskQueue_.empty()) {
                break;
            }

            if (!taskQueue_.empty()) {
                task = std::move(taskQueue_.front());
                taskQueue_.pop();
            }
        }

        if (task) {
            sql::Connection* con = DBConnectionPool::Instance().Borrow();
            if (con) {
                try {
                    task(con);
                    totalLogsProcessed_++;
                } catch (std::exception& e) {
                    std::cerr << "[LogManager] Task Error: " << e.what() << std::endl;
                }
                DBConnectionPool::Instance().Return(con);
            } else {
                std::cerr << "[LogManager] Failed to borrow DB connection!" << std::endl;
            }
        }
    }
}
