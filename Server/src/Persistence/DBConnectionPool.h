#pragma once

#include <mysql_driver.h>
#include <mysql_connection.h>
#include <vector>
#include <mutex>
#include <string>

class DBConnectionPool {
public:
    // 싱글톤 인스턴스 접근
    static DBConnectionPool& Instance();

    // 초기화
    void Initialize(const std::string& url, const std::string& user, const std::string& pass, int poolSize);

    // 연결 대여
    sql::Connection* Borrow();

    // 연결 반납
    void Return(sql::Connection* con);

    // 복사 생성자 및 대입 연산자 삭제 (싱글톤 보장)
    DBConnectionPool(const DBConnectionPool&) = delete;
    void operator=(const DBConnectionPool&) = delete;

private:
    // 생성자와 소멸자를 private으로 숨김
    DBConnectionPool();
    ~DBConnectionPool();

    // 내부 헬퍼 함수
    sql::Connection* CreateConnection();

private:
    sql::mysql::MySQL_Driver* driver_ = nullptr;
    std::vector<sql::Connection*> connections_;
    std::mutex mutex_;
    std::string url_;
    std::string user_;
    std::string pass_;
};