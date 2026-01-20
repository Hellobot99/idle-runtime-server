#include "UserDAO.h"
#include <cppconn/exception.h>
#include <iostream>

int64_t UserDAO::FindUserByAuthKey(sql::Connection* con, const std::string& authType, const std::string& authKey) {
    if (!con) return -1;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
            "SELECT user_id FROM user_auth WHERE auth_type = ? AND auth_key = ?"
        ));
        pstmt->setString(1, authType);
        pstmt->setString(2, authKey);

        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        if (res->next()) {
            return res->getInt64("user_id");
        }
        return -1;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] FindUser Error: " << e.what() << std::endl;
        return -1;
    }
}

int64_t UserDAO::CreateUser(sql::Connection* con, const std::string& authType, const std::string& authKey, const std::string& defaultUsername) {
    if (!con) return -1;

    try {
        con->setAutoCommit(false);

        std::unique_ptr<sql::PreparedStatement> pstmtUser(con->prepareStatement(
            "INSERT INTO users (username) VALUES (?)"
        ));
        pstmtUser->setString(1, defaultUsername);
        pstmtUser->executeUpdate();

        std::unique_ptr<sql::PreparedStatement> pstmtId(con->prepareStatement("SELECT LAST_INSERT_ID()"));
        std::unique_ptr<sql::ResultSet> resId(pstmtId->executeQuery());
        
        int64_t newUserId = -1;
        if (resId->next()) {
            newUserId = resId->getInt64(1);
        }

        if (newUserId == -1) throw sql::SQLException("Failed to retrieve new user ID");

        std::unique_ptr<sql::PreparedStatement> pstmtAuth(con->prepareStatement(
            "INSERT INTO user_auth (user_id, auth_type, auth_key) VALUES (?, ?, ?)"
        ));
        pstmtAuth->setInt64(1, newUserId);
        pstmtAuth->setString(2, authType);
        pstmtAuth->setString(3, authKey);
        pstmtAuth->executeUpdate();

        SaveHardware(con, newUserId, {1, 1, 1}); 

        con->commit();
        con->setAutoCommit(true);

        return newUserId;

    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] CreateUser Error: " << e.what() << std::endl;
        try {
            con->rollback();
            con->setAutoCommit(true);
        } catch (...) {}
        return -1;
    }
}

bool UserDAO::LoadFullPlayerData(sql::Connection* con, int64_t userId, PlayerData& outData) {
    if (!con) return false;

    try {
        // LEFT JOIN을 사용하여 하드웨어 정보가 없더라도 유저 정보는 가져옴
        std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
            "SELECT u.id, u.username, h.cpu_level, h.ram_level "
            "FROM users u "
            "LEFT JOIN user_hardware h ON u.id = h.user_id "
            "WHERE u.id = ?"
        ));
        pstmt->setInt64(1, userId);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        if (res->next()) {
            outData.playerId = res->getInt64("id");
            // outData.username = res->getString("username"); // 필요하다면
            
            // 하드웨어 정보 (NULL일 경우 0으로 처리)
            outData.hardware.cpuLevel = res->getInt("cpu_level");
            outData.hardware.ramLevel = res->getInt("ram_level");
            return true;
        }
        return false;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] Load Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::SaveHardware(sql::Connection* con, int64_t userId, const HardwareInfo& hw) {
    if (!con) return false;

    try {
        // INSERT ... ON DUPLICATE KEY UPDATE 구문 (있으면 수정, 없으면 추가)
        std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
            "INSERT INTO user_hardware (user_id, cpu_level, ram_level, network_level) "
            "VALUES (?, ?, ?, ?) "
            "ON DUPLICATE KEY UPDATE cpu_level = ?, ram_level = ?"
        ));

        // VALUES
        pstmt->setInt64(1, userId);
        pstmt->setInt(2, hw.cpuLevel);
        pstmt->setInt(3, hw.ramLevel);
        pstmt->setInt(4, 0); // network_level (임시 0)

        // UPDATE
        pstmt->setInt(5, hw.cpuLevel);
        pstmt->setInt(6, hw.ramLevel);

        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveHardware Error: " << e.what() << std::endl;
        return false;
    }
}