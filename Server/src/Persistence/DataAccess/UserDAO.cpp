#include "UserDAO.h"

#include <cppconn/exception.h>

#include <iostream>

UserDAO::UserLoginInfo UserDAO::FindUserByAuthKey(sql::Connection* con, const std::string& authType,
                                                  const std::string& authKey) {
    if (!con) return {-1, "", 0};

    try {
        // user_auth 테이블과 users 테이블을 조인해서 ID, 닉네임, crew_id까지 한 번에 조회
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT u.id, u.username, IFNULL(u.crew_id, 0) as crew_id "
                                  "FROM user_auth a "
                                  "JOIN users u ON a.user_id = u.id "
                                  "WHERE a.auth_type = ? AND a.auth_key = ?"));
        pstmt->setString(1, authType);
        pstmt->setString(2, authKey);

        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        if (res->next()) {
            UserLoginInfo info;
            info.userId = res->getInt64("id");
            info.nickname = res->getString("username");
            info.crewId = res->getInt("crew_id");

            std::cout << "[UserDAO] FindUserByAuthKey SUCCESS - UserID: " << info.userId
                      << ", Nickname: " << info.nickname << ", CrewID: " << info.crewId << std::endl;
            return info;
        }
        std::cout << "[UserDAO] FindUserByAuthKey FAILED - User not found" << std::endl;
        return {-1, "", 0};  // 유저 없음
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] FindUserByAuthKey Error: " << e.what() << std::endl;
        return {-1, "", 0};
    }
}

int64_t UserDAO::CreateUser(sql::Connection* con, const std::string& authType, const std::string& authKey,
                            const std::string& defaultUsername) {
    if (!con) return -1;

    try {
        con->setAutoCommit(false);

        std::unique_ptr<sql::PreparedStatement> pstmtUser(
            con->prepareStatement("INSERT INTO users (username) VALUES (?)"));
        pstmtUser->setString(1, defaultUsername);
        pstmtUser->executeUpdate();

        std::unique_ptr<sql::PreparedStatement> pstmtId(con->prepareStatement("SELECT LAST_INSERT_ID()"));
        std::unique_ptr<sql::ResultSet> resId(pstmtId->executeQuery());

        int64_t newUserId = -1;
        if (resId->next()) {
            newUserId = resId->getInt64(1);
        }

        if (newUserId == -1) throw sql::SQLException("Failed to retrieve new user ID");

        std::unique_ptr<sql::PreparedStatement> pstmtAuth(
            con->prepareStatement("INSERT INTO user_auth (user_id, auth_type, auth_key) VALUES (?, ?, ?)"));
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
        } catch (...) {
        }
        return -1;
    }
}

bool UserDAO::LoadFullPlayerData(sql::Connection* con, int64_t userId, PlayerData& outData) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT u.id, u.username, u.credits, u.dia, u.level, u.exp, "
                                  "h.cpu_level, h.ram_level, h.network_level "
                                  "FROM users u "
                                  "LEFT JOIN user_hardware h ON u.id = h.user_id "
                                  "WHERE u.id = ?"));
        pstmt->setInt64(1, userId);

        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        if (res->next()) {
            outData.playerId = res->getInt64("id");
            outData.credits = res->getUInt64("credits");
            outData.dia = res->getUInt64("dia");
            outData.level = res->getInt("level");
            outData.exp = res->getUInt64("exp");

            outData.hardware.cpuLevel = res->getInt("cpu_level");
            outData.hardware.ramLevel = res->getInt("ram_level");
            outData.hardware.networkLevel = res->getInt("network_level");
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
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT INTO user_hardware (user_id, cpu_level, ram_level, network_level) "
                                  "VALUES (?, ?, ?, ?) "
                                  "ON DUPLICATE KEY UPDATE cpu_level = ?, ram_level = ?"));

        // VALUES
        pstmt->setInt64(1, userId);
        pstmt->setInt(2, hw.cpuLevel);
        pstmt->setInt(3, hw.ramLevel);
        pstmt->setInt(4, hw.networkLevel);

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

bool UserDAO::SaveUserCredits(sql::Connection* con, int64_t userId, uint64_t credits) {
    if (!con) return false;
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET credits = ? WHERE id = ?"));
        pstmt->setUInt64(1, credits);
        pstmt->setInt64(2, userId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        return false;
    }
}

bool UserDAO::SaveUserLevelExp(sql::Connection* con, int64_t userId, int32_t level, int64_t exp) {
    if (!con) return false;
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET level = ?, exp = ? WHERE id = ?"));
        pstmt->setInt(1, level);
        pstmt->setInt64(2, exp);
        pstmt->setInt64(3, userId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveUserLevelExp Error: " << e.what() << std::endl;
        return false;
    }
}

int32_t UserDAO::CreateCrew(sql::Connection* con, const std::string& name, uint64_t leaderUid,
                            const std::string& notice) {
    if (!con) {
        std::cerr << "[UserDAO] CreateCrew - No DB connection!" << std::endl;
        return -1;
    }

    std::cout << "[UserDAO] CreateCrew START - Name: " << name << ", LeaderUID: " << leaderUid << ", Notice: " << notice
              << std::endl;

    try {
        // 1. 크루 생성 (INSERT)
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT INTO crews (name, leader_uid, notice) VALUES (?, ?, ?)"));
        pstmt->setString(1, name);
        pstmt->setUInt64(2, leaderUid);
        pstmt->setString(3, notice);
        pstmt->executeUpdate();
        std::cout << "[UserDAO] Crew inserted into DB - Name: " << name << std::endl;

        // 2. 생성된 ID 가져오기 (LAST_INSERT_ID)
        std::unique_ptr<sql::PreparedStatement> pstmtId(con->prepareStatement("SELECT LAST_INSERT_ID()"));
        std::unique_ptr<sql::ResultSet> res(pstmtId->executeQuery());

        if (res->next()) {
            int32_t newCrewId = res->getInt(1);
            std::cout << "[UserDAO] New CrewID generated: " << newCrewId << std::endl;

            // 3. 길드장의 정보도 업데이트 (users 테이블의 crew_id 설정)
            std::unique_ptr<sql::PreparedStatement> pstmtUpdate(
                con->prepareStatement("UPDATE users SET crew_id = ? WHERE id = ?"));
            pstmtUpdate->setInt(1, newCrewId);
            pstmtUpdate->setUInt64(2, leaderUid);
            pstmtUpdate->executeUpdate();
            std::cout << "[UserDAO] Leader's crew_id updated in DB - LeaderUID: " << leaderUid
                      << ", CrewID: " << newCrewId << std::endl;

            std::cout << "[UserDAO] CreateCrew SUCCESS - CrewID: " << newCrewId << ", Name: " << name << std::endl;
            return newCrewId;  // DB에서 만든 ID 반환
        }
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] CreateCrew Error: " << e.what() << " (Name: " << name << ", LeaderUID: " << leaderUid
                  << ")" << std::endl;
    }
    std::cerr << "[UserDAO] CreateCrew FAILED - Name: " << name << std::endl;
    return -1;  // 실패
}

bool UserDAO::DeleteCrew(sql::Connection* con, int32_t crewId) {
    if (!con) {
        std::cerr << "[UserDAO] DeleteCrew - No DB connection!" << std::endl;
        return false;
    }

    std::cout << "[UserDAO] DeleteCrew START - CrewID: " << crewId << std::endl;

    try {
        // 1. 크루에 속한 모든 유저의 crew_id를 0으로 변경
        std::unique_ptr<sql::PreparedStatement> pstmtUsers(
            con->prepareStatement("UPDATE users SET crew_id = 0 WHERE crew_id = ?"));
        pstmtUsers->setInt(1, crewId);
        int updatedRows = pstmtUsers->executeUpdate();
        std::cout << "[UserDAO] Members' crew_id reset - CrewID: " << crewId << ", AffectedUsers: " << updatedRows
                  << std::endl;

        // 2. 크루 삭제
        std::unique_ptr<sql::PreparedStatement> pstmtCrew(con->prepareStatement("DELETE FROM crews WHERE id = ?"));
        pstmtCrew->setInt(1, crewId);
        int deletedRows = pstmtCrew->executeUpdate();
        std::cout << "[UserDAO] Crew deleted from DB - CrewID: " << crewId << ", DeletedRows: " << deletedRows
                  << std::endl;

        std::cout << "[UserDAO] DeleteCrew SUCCESS - CrewID: " << crewId << std::endl;
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] DeleteCrew Error: " << e.what() << " (CrewID: " << crewId << ")" << std::endl;
        return false;
    }
}

bool UserDAO::UpdateUserCrewId(sql::Connection* con, uint64_t userId, int32_t crewId) {
    if (!con) {
        std::cerr << "[UserDAO] UpdateUserCrewId - No DB connection!" << std::endl;
        return false;
    }

    std::cout << "[UserDAO] UpdateUserCrewId - UserID: " << userId << ", CrewID: " << crewId << std::endl;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET crew_id = ? WHERE id = ?"));
        pstmt->setInt(1, crewId);
        pstmt->setUInt64(2, userId);
        int updatedRows = pstmt->executeUpdate();
        std::cout << "[UserDAO] UpdateUserCrewId SUCCESS - UserID: " << userId << ", CrewID: " << crewId
                  << ", AffectedRows: " << updatedRows << std::endl;
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] UpdateUserCrewId Error: " << e.what() << " (UserID: " << userId
                  << ", CrewID: " << crewId << ")" << std::endl;
        return false;
    }
}

bool UserDAO::RemoveCrewMember(sql::Connection* con, uint64_t userId) {
    if (!con) {
        std::cerr << "[UserDAO] RemoveCrewMember - No DB connection!" << std::endl;
        return false;
    }

    std::cout << "[UserDAO] RemoveCrewMember - UserID: " << userId << std::endl;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET crew_id = 0 WHERE id = ?"));
        pstmt->setUInt64(1, userId);
        int updatedRows = pstmt->executeUpdate();
        std::cout << "[UserDAO] RemoveCrewMember SUCCESS - UserID: " << userId << ", AffectedRows: " << updatedRows
                  << std::endl;
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] RemoveCrewMember Error: " << e.what() << " (UserID: " << userId << ")" << std::endl;
        return false;
    }
}

std::vector<CrewData> UserDAO::LoadAllCrews(sql::Connection* con) {
    std::vector<CrewData> crews;
    if (!con) {
        std::cerr << "[UserDAO] LoadAllCrews - No DB connection!" << std::endl;
        return crews;
    }

    std::cout << "[UserDAO] LoadAllCrews START" << std::endl;

    try {
        // 1. crews 테이블에서 모든 크루 정보 가져오기
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT id, name, leader_uid, notice FROM crews"));
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        while (res->next()) {
            CrewData crew;
            crew.crewId = res->getInt("id");
            crew.name = res->getString("name");
            crew.leaderId = res->getUInt64("leader_uid");
            crew.notice = res->getString("notice");

            // 2. 이 크루에 속한 모든 멤버 ID 가져오기
            std::unique_ptr<sql::PreparedStatement> pstmtMembers(
                con->prepareStatement("SELECT id FROM users WHERE crew_id = ?"));
            pstmtMembers->setInt(1, crew.crewId);
            std::unique_ptr<sql::ResultSet> resMembers(pstmtMembers->executeQuery());

            while (resMembers->next()) {
                crew.memberIds.push_back(resMembers->getUInt64("id"));
            }

            crews.push_back(crew);
        }

        std::cout << "[UserDAO] LoadAllCrews SUCCESS - Total crews: " << crews.size() << std::endl;
    } catch (sql::SQLException& e) {
        std::cerr << "[DAO] LoadAllCrews Error: " << e.what() << std::endl;
    }

    return crews;
}