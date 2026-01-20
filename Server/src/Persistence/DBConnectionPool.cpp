#include "DBConnectionPool.h"

#include <cppconn/exception.h>

#include <iostream>

DBConnectionPool& DBConnectionPool::Instance() {
    static DBConnectionPool instance;
    return instance;
}

DBConnectionPool::DBConnectionPool() {
    try {
        driver_ = sql::mysql::get_mysql_driver_instance();
    } catch (sql::SQLException& e) {
        std::cerr << "[DBConnectionPool] Driver Init Error: " << e.what() << std::endl;
    }
}

DBConnectionPool::~DBConnectionPool() {
    // 풀에 남아있는 연결 메모리 해제
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto* con : connections_) {
        delete con;
    }
    connections_.clear();
}

void DBConnectionPool::Initialize(const std::string& url, const std::string& user, const std::string& pass,
                                  int poolSize) {
    url_ = url;
    user_ = user;
    pass_ = pass;

    std::lock_guard<std::mutex> lock(mutex_);  // 초기화 시에도 락을 거는 것이 안전
    try {
        if (!driver_) driver_ = sql::mysql::get_mysql_driver_instance();

        for (int i = 0; i < poolSize; ++i) {
            sql::Connection* con = CreateConnection();
            if (con) {
                connections_.push_back(con);
            }
        }
        std::cout << "[DBConnectionPool] Initialized with " << connections_.size() << " connections." << std::endl;
    } catch (sql::SQLException& e) {
        std::cerr << "[DBConnectionPool] Initialize Error: " << e.what() << std::endl;
    }
}

sql::Connection* DBConnectionPool::Borrow() {
    std::lock_guard<std::mutex> lock(mutex_);

    if (connections_.empty()) {
        // 풀이 비어있으면 새로 생성해서 반환 (임시 연결)
        return CreateConnection();
    }

    sql::Connection* con = connections_.back();
    connections_.pop_back();

    // 연결이 유효한지 체크하고, 끊겼으면 재연결 시도 (선택 사항)
    if (con && !con->isValid()) {
        delete con;
        return CreateConnection();
    }

    return con;
}

void DBConnectionPool::Return(sql::Connection* con) {
    if (!con) return;

    std::lock_guard<std::mutex> lock(mutex_);
    connections_.push_back(con);
}

sql::Connection* DBConnectionPool::CreateConnection() {
    if (!driver_) return nullptr;

    try {
        auto* con = driver_->connect(url_, user_, pass_);
        // 스키마 설정 (필요시 파라미터로 빼는 것도 좋음)
        con->setSchema("game_db");
        return con;
    } catch (sql::SQLException& e) {
        std::cerr << "[DBConnectionPool] Connect Failed: " << e.what() << std::endl;
        return nullptr;
    }
}