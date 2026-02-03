#pragma once

#include <mysql_connection.h>
#include <cppconn/exception.h>
#include <cppconn/prepared_statement.h>

#include <chrono>
#include <functional>
#include <iostream>
#include <thread>

/**
 * DBRetryHelper: DB 쿼리 실행 시 연결 끊김 자동 재시도
 *
 * 특징:
 * - 연결 끊김 에러 감지 (CR_SERVER_GONE_ERROR, CR_SERVER_LOST 등)
 * - 자동 재시도 (최대 3회)
 * - 지수 백오프 (exponential backoff)
 */
class DBRetryHelper {
   public:
    /**
     * DB 작업을 재시도와 함께 실행
     *
     * @param operation DB 작업 람다 (sql::Connection* 사용)
     * @param maxRetries 최대 재시도 횟수 (기본 3)
     * @param baseDelayMs 기본 대기 시간 (기본 100ms)
     * @return 작업 성공 여부
     */
    template <typename Func>
    static bool ExecuteWithRetry(Func operation, int maxRetries = 3, int baseDelayMs = 100) {
        for (int attempt = 0; attempt <= maxRetries; ++attempt) {
            try {
                operation();
                return true;  // 성공

            } catch (sql::SQLException& e) {
                int errorCode = e.getErrorCode();

                // 연결 끊김 관련 에러 코드 체크
                if (IsConnectionError(errorCode)) {
                    if (attempt < maxRetries) {
                        // 재시도 가능
                        int delayMs = baseDelayMs * (1 << attempt);  // 지수 백오프
                        std::cerr << "[DBRetryHelper] Connection error (code: " << errorCode << "): " << e.what()
                                  << " | Retry " << (attempt + 1) << "/" << maxRetries
                                  << " after " << delayMs << "ms" << std::endl;
                        std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
                        continue;
                    } else {
                        // 재시도 한계 도달
                        std::cerr << "[DBRetryHelper] Connection error after " << maxRetries
                                  << " retries: " << e.what() << std::endl;
                        return false;
                    }
                } else {
                    // 연결 끊김이 아닌 다른 에러 (재시도 불필요)
                    std::cerr << "[DBRetryHelper] SQL error (non-connection): " << e.what()
                              << " | Error code: " << errorCode << std::endl;
                    return false;
                }
            } catch (std::exception& e) {
                std::cerr << "[DBRetryHelper] Unexpected error: " << e.what() << std::endl;
                return false;
            }
        }

        return false;
    }

   private:
    /**
     * MySQL 연결 끊김 에러 코드 체크
     *
     * 주요 에러 코드:
     * - 2006 (CR_SERVER_GONE_ERROR): MySQL server has gone away
     * - 2013 (CR_SERVER_LOST): Lost connection to MySQL server during query
     * - 2055 (CR_SERVER_LOST_EXTENDED): Lost connection with extended info
     */
    static bool IsConnectionError(int errorCode) {
        return errorCode == 2006 ||  // CR_SERVER_GONE_ERROR
               errorCode == 2013 ||  // CR_SERVER_LOST
               errorCode == 2055 ||  // CR_SERVER_LOST_EXTENDED
               errorCode == 4031;    // ER_CLIENT_INTERACTION_TIMEOUT
    }
};
