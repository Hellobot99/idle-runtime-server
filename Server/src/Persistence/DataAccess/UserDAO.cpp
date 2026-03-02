#include "UserDAO.h"

#include <cppconn/exception.h>

#include <ctime>
#include <iostream>
#include <unordered_map>

UserDAO::UserLoginInfo UserDAO::FindUserByAuthKey(sql::Connection* con, const std::string& authType,
                                                  const std::string& authKey) {
    if (!con) return {-1, "", 0};

    try {  // user_auth 테이블과 users 테이블을 조인해서 ID, 닉네임, crew_id까지 한 번에 조회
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

            return info;
        }
        return {-1, "", 0};  // 유저 없음
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] FindUserByAuthKey Error: " << e.what() << std::endl;
        return {-1, "", 0};
    }
}

std::vector<UserDAO::UserAuthinfo> UserDAO::LoadAllUserAuth(sql::Connection* con) {
    if (!con) return {};
    std::vector<UserDAO::UserAuthinfo> result;

    try {
        // user_auth 테이블과 users 테이블을 조인해서 ID, 닉네임, crew_id까지 한 번에 조회
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT u.id, u.username, IFNULL(u.crew_id, 0) as crew_id, a.auth_type, a.auth_key "
                                  "FROM user_auth a "
                                  "JOIN users u ON a.user_id = u.id "));

        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        while (res->next()) {
            UserAuthinfo temp;
            temp.userId = res->getInt64("id");
            temp.nickname = res->getString("username");
            temp.crewId = res->getInt("crew_id");
            temp.authType = res->getString("auth_type");
            temp.authKey = res->getString("auth_key");
            result.push_back(temp);
        }

        return result;

    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] FindUserByAuthKey Error: " << e.what() << std::endl;
        return {};
    }
}

int64_t UserDAO::CreateUser(sql::Connection* con, const std::string& authType, const std::string& authKey,
                            const std::string& defaultUsername) {
    if (!con) return -1;

    try {
        con->setAutoCommit(false);

        std::unique_ptr<sql::PreparedStatement> pstmtUser(
            con->prepareStatement("INSERT INTO users (username, level) VALUES (?, ?)"));
        pstmtUser->setString(1, defaultUsername);
        pstmtUser->setInt64(2, 0);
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
            con->prepareStatement("SELECT u.id, u.username, u.credits, u.dia, u.level, u.exp, u.icon_id, "
                                  "IFNULL(u.crew_id, 0) as crew_id, "
                                  "IFNULL(u.infamy_level, 0) as infamy_level, "
                                  "IFNULL(u.infamy_points, 0) as infamy_points, "
                                  "IFNULL(u.last_cps_calc_time, 0) as last_cps_calc_time, "
                                  "IFNULL(u.last_logout_time, 0) as last_logout_time, "
                                  "h.cpu_level, h.ram_level, h.network_level "
                                  "FROM users u "
                                  "LEFT JOIN user_hardware h ON u.id = h.user_id "
                                  "WHERE u.id = ?"));
        pstmt->setInt64(1, userId);

        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        if (res->next()) {
            outData.playerId = res->getInt64("id");
            outData.nickname = res->getString("username");
            outData.crewId = res->getInt("crew_id");
            outData.credits = res->getUInt64("credits");
            outData.dia = res->getUInt64("dia");
            outData.level = res->getInt("level");
            outData.exp = res->getUInt64("exp");
            outData.iconId = res->getUInt64("icon_id");
            outData.infamyLevel = res->getInt("infamy_level");
            outData.infamyPoints = res->getInt64("infamy_points");
            outData.lastCpsCalcTime = res->getInt64("last_cps_calc_time");
            outData.lastLogoutTime = res->getInt64("last_logout_time");

            outData.hardware.cpuLevel = res->getInt("cpu_level");
            outData.hardware.ramLevel = res->getInt("ram_level");
            outData.hardware.networkLevel = res->getInt("network_level");

            // 메가코프 진행 정보 로드
            LoadMegaCorpProgress(con, userId, outData.megaCorp);

            // 툴 정보 로드
            LoadUserTools(con, userId, outData.ownedTools, outData.equippedTools);

            // 악명 스킬 로드
            LoadUserSkills(con, userId, outData.skills);

            // 일일 던전 로드
            LoadDailyDungeon(con, userId, outData.dailyDungeon);

            // 업적 로드
            LoadUserAchievements(con, userId, outData.completedAchievements);

            // 카운터 로드
            LoadUserCounters(con, userId, outData.counters);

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
                                  "ON DUPLICATE KEY UPDATE cpu_level = ?, ram_level = ?, network_level = ?"));

        // VALUES
        pstmt->setInt64(1, userId);
        pstmt->setInt(2, hw.cpuLevel);
        pstmt->setInt(3, hw.ramLevel);
        pstmt->setInt(4, hw.networkLevel);

        // UPDATE
        pstmt->setInt(5, hw.cpuLevel);
        pstmt->setInt(6, hw.ramLevel);
        pstmt->setInt(7, hw.networkLevel);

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

bool UserDAO::SaveUserCreditsAndTime(sql::Connection* con, int64_t userId, uint64_t credits, int64_t lastCpsCalcTime) {
    if (!con) return false;
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET credits = ?, last_cps_calc_time = ? WHERE id = ?"));
        pstmt->setUInt64(1, credits);
        pstmt->setInt64(2, lastCpsCalcTime);
        pstmt->setInt64(3, userId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveUserCreditsAndTime Error: " << e.what() << std::endl;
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

bool UserDAO::SaveLastLogoutTime(sql::Connection* con, int64_t userId, int64_t logoutTime) {
    if (!con) return false;
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET last_logout_time = ? WHERE id = ?"));
        pstmt->setInt64(1, logoutTime);
        pstmt->setInt64(2, userId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveLastLogoutTime Error: " << e.what() << std::endl;
        return false;
    }
}

int32_t UserDAO::CreateCrew(sql::Connection* con, const std::string& name, uint64_t leaderUid,
                            const std::string& notice) {
    if (!con) {
        std::cerr << "[UserDAO] CreateCrew - No DB connection!" << std::endl;
        return -1;
    }

    try {
        // 1. 크루 생성 (INSERT)
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT INTO crews (name, leader_uid, notice) VALUES (?, ?, ?)"));
        pstmt->setString(1, name);
        pstmt->setUInt64(2, leaderUid);
        pstmt->setString(3, notice);
        pstmt->executeUpdate();

        // 2. 생성된 ID 가져오기 (LAST_INSERT_ID)
        std::unique_ptr<sql::PreparedStatement> pstmtId(con->prepareStatement("SELECT LAST_INSERT_ID()"));
        std::unique_ptr<sql::ResultSet> res(pstmtId->executeQuery());

        if (res->next()) {
            int32_t newCrewId = res->getInt(1);

            // 3. 길드장의 정보도 업데이트 (users 테이블의 crew_id 설정)
            std::unique_ptr<sql::PreparedStatement> pstmtUpdate(
                con->prepareStatement("UPDATE users SET crew_id = ? WHERE id = ?"));
            pstmtUpdate->setInt(1, newCrewId);
            pstmtUpdate->setUInt64(2, leaderUid);
            pstmtUpdate->executeUpdate();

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

    try {
        // 1. 크루에 속한 모든 유저의 crew_id를 0으로 변경
        std::unique_ptr<sql::PreparedStatement> pstmtUsers(
            con->prepareStatement("UPDATE users SET crew_id = 0 WHERE crew_id = ?"));
        pstmtUsers->setInt(1, crewId);
        int updatedRows = pstmtUsers->executeUpdate();

        // 2. 크루 삭제
        std::unique_ptr<sql::PreparedStatement> pstmtCrew(con->prepareStatement("DELETE FROM crews WHERE id = ?"));
        pstmtCrew->setInt(1, crewId);
        int deletedRows = pstmtCrew->executeUpdate();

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

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET crew_id = ? WHERE id = ?"));
        pstmt->setInt(1, crewId);
        pstmt->setUInt64(2, userId);
        int updatedRows = pstmt->executeUpdate();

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

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET crew_id = 0, crew_role = 0 WHERE id = ?"));
        pstmt->setUInt64(1, userId);
        int updatedRows = pstmt->executeUpdate();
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

    try {
        // 1. crews 테이블에서 모든 크루 정보 가져오기 (리더 닉네임 JOIN)
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT c.id, c.name, c.leader_uid, c.notice, "
                                  "IFNULL(c.crew_level, 1) as crew_level, "
                                  "IFNULL(c.crew_exp, 0) as crew_exp, "
                                  "IFNULL(c.total_donations, 0) as total_donations, "
                                  "IFNULL(u.username, 'Unknown') as leader_name "
                                  "FROM crews c LEFT JOIN users u ON c.leader_uid = u.id"));
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        while (res->next()) {
            CrewData crew;
            crew.crewId = res->getInt("id");
            crew.name = res->getString("name");
            crew.leaderId = res->getUInt64("leader_uid");
            crew.leaderName = res->getString("leader_name");
            crew.notice = res->getString("notice");
            crew.crewLevel = res->getInt("crew_level");
            crew.crewExp = res->getInt64("crew_exp");
            crew.totalDonations = res->getInt64("total_donations");

            // 2. 이 크루에 속한 모든 멤버 정보 가져오기
            std::unique_ptr<sql::PreparedStatement> pstmtMembers(
                con->prepareStatement("SELECT id, IFNULL(username, '') as username, "
                                      "IFNULL(level, 1) as level, IFNULL(infamy_level, 0) as infamy_level, "
                                      "IFNULL(crew_role, 1) as crew_role FROM users WHERE crew_id = ?"));
            pstmtMembers->setInt(1, crew.crewId);
            std::unique_ptr<sql::ResultSet> resMembers(pstmtMembers->executeQuery());

            while (resMembers->next()) {
                CrewMemberData member;
                member.playerId = resMembers->getUInt64("id");
                member.nickname = resMembers->getString("username");
                member.level = resMembers->getInt("level");
                member.infamyLevel = resMembers->getInt("infamy_level");
                member.role = resMembers->getInt("crew_role");
                crew.members.push_back(member);
            }

            // 3. 가입 신청 목록 가져오기
            crew.pendingRequests = LoadCrewPendingRequests(con, crew.crewId);

            crews.push_back(crew);
        }
    } catch (sql::SQLException& e) {
        std::cerr << "[DAO] LoadAllCrews Error: " << e.what() << std::endl;
    }

    return crews;
}

// =============================================================
// 메가코프 관련 DAO 함수들
// =============================================================

bool UserDAO::LoadMegaCorpProgress(sql::Connection* con, int64_t userId, MegaCorpProgress& outData) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT current_stage_id, max_cleared_id, "
                                  "UNIX_TIMESTAMP(entry_time) as entry_time, "
                                  "total_credit_per_sec, "
                                  "UNIX_TIMESTAMP(last_reward_time) as last_reward_time "
                                  "FROM user_megacorp WHERE user_id = ?"));
        pstmt->setInt64(1, userId);

        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        if (res->next()) {
            outData.currentStageId = res->getInt("current_stage_id");
            outData.maxClearedId = res->getInt("max_cleared_id");
            outData.entryTime = res->getInt64("entry_time");
            outData.totalCreditPerSec = res->getDouble("total_credit_per_sec");
            outData.lastRewardTime = res->getInt64("last_reward_time");
            return true;
        }

        // 데이터가 없으면 기본값으로 새로 생성
        outData = MegaCorpProgress{};
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] LoadMegaCorpProgress Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::SaveMegaCorpProgress(sql::Connection* con, int64_t userId, const MegaCorpProgress& data) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT INTO user_megacorp (user_id, current_stage_id, max_cleared_id, "
                                  "entry_time, total_credit_per_sec, last_reward_time) "
                                  "VALUES (?, ?, ?, FROM_UNIXTIME(?), ?, FROM_UNIXTIME(?)) "
                                  "ON DUPLICATE KEY UPDATE "
                                  "current_stage_id = VALUES(current_stage_id), "
                                  "max_cleared_id = VALUES(max_cleared_id), "
                                  "entry_time = VALUES(entry_time), "
                                  "total_credit_per_sec = VALUES(total_credit_per_sec), "
                                  "last_reward_time = VALUES(last_reward_time)"));

        pstmt->setInt64(1, userId);
        pstmt->setInt(2, data.currentStageId);
        pstmt->setInt(3, data.maxClearedId);
        if (data.entryTime > 0) {
            pstmt->setInt64(4, data.entryTime);
        } else {
            pstmt->setNull(4, 0);
        }
        pstmt->setDouble(5, data.totalCreditPerSec);
        pstmt->setInt64(6, data.lastRewardTime > 0 ? data.lastRewardTime : std::time(nullptr));

        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveMegaCorpProgress Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::UpdateMegaCorpEntryTime(sql::Connection* con, int64_t userId, int64_t entryTime) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT INTO user_megacorp (user_id, entry_time) "
                                  "VALUES (?, FROM_UNIXTIME(?)) "
                                  "ON DUPLICATE KEY UPDATE entry_time = FROM_UNIXTIME(?)"));

        pstmt->setInt64(1, userId);
        pstmt->setInt64(2, entryTime);
        pstmt->setInt64(3, entryTime);

        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] UpdateMegaCorpEntryTime Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::UpdateMegaCorpClear(sql::Connection* con, int64_t userId, int32_t clearedId, int32_t nextStageId,
                                  double addCreditPerSec) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT INTO user_megacorp (user_id, current_stage_id, max_cleared_id, "
                                  "entry_time, total_credit_per_sec) "
                                  "VALUES (?, ?, ?, NULL, ?) "
                                  "ON DUPLICATE KEY UPDATE "
                                  "current_stage_id = ?, "
                                  "max_cleared_id = GREATEST(max_cleared_id, ?), "
                                  "entry_time = NULL, "
                                  "total_credit_per_sec = total_credit_per_sec + ?"));

        pstmt->setInt64(1, userId);
        pstmt->setInt(2, nextStageId);
        pstmt->setInt(3, clearedId);
        pstmt->setDouble(4, addCreditPerSec);
        pstmt->setInt(5, nextStageId);
        pstmt->setInt(6, clearedId);
        pstmt->setDouble(7, addCreditPerSec);

        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] UpdateMegaCorpClear Error: " << e.what() << std::endl;
        return false;
    }
}

// =============================================================
// 툴 시스템 DAO 함수들
// =============================================================

bool UserDAO::LoadUserTools(sql::Connection* con, int64_t userId, std::vector<int>& outOwned,
                            std::vector<int>& outEquipped) {
    if (!con) return false;

    try {
        // 1. 보유 툴 로드
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT tool_id FROM user_tools WHERE user_id = ?"));
        pstmt->setInt64(1, userId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        while (res->next()) {
            outOwned.push_back(res->getInt("tool_id"));
        }

        // 2. 장착 툴 로드 (슬롯 순서대로)
        std::unique_ptr<sql::PreparedStatement> pstmt2(
            con->prepareStatement("SELECT tool_id FROM user_equipped_tools "
                                  "WHERE user_id = ? ORDER BY slot_index ASC"));
        pstmt2->setInt64(1, userId);
        std::unique_ptr<sql::ResultSet> res2(pstmt2->executeQuery());

        while (res2->next()) {
            outEquipped.push_back(res2->getInt("tool_id"));
        }

        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] LoadUserTools Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::AddUserTool(sql::Connection* con, int64_t userId, int toolId) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT IGNORE INTO user_tools (user_id, tool_id) VALUES (?, ?)"));
        pstmt->setInt64(1, userId);
        pstmt->setInt(2, toolId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] AddUserTool Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::RemoveUserTool(sql::Connection* con, int64_t userId, int toolId) {
    if (!con) return false;

    try {
        // 1. 장착 해제 (장착 중이면)
        std::unique_ptr<sql::PreparedStatement> pstmt1(
            con->prepareStatement("DELETE FROM user_equipped_tools WHERE user_id = ? AND tool_id = ?"));
        pstmt1->setInt64(1, userId);
        pstmt1->setInt(2, toolId);
        pstmt1->executeUpdate();

        // 2. 보유 목록에서 삭제
        std::unique_ptr<sql::PreparedStatement> pstmt2(
            con->prepareStatement("DELETE FROM user_tools WHERE user_id = ? AND tool_id = ?"));
        pstmt2->setInt64(1, userId);
        pstmt2->setInt(2, toolId);
        pstmt2->executeUpdate();

        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] RemoveUserTool Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::SaveEquippedTools(sql::Connection* con, int64_t userId, const std::vector<int>& equippedTools) {
    if (!con) return false;

    try {
        // 1. 기존 장착 정보 전부 삭제
        std::unique_ptr<sql::PreparedStatement> pstmtDel(
            con->prepareStatement("DELETE FROM user_equipped_tools WHERE user_id = ?"));
        pstmtDel->setInt64(1, userId);
        pstmtDel->executeUpdate();

        // 2. 새 장착 정보 삽입 (슬롯 인덱스 순서대로)
        if (!equippedTools.empty()) {
            std::unique_ptr<sql::PreparedStatement> pstmtIns(
                con->prepareStatement("INSERT INTO user_equipped_tools (user_id, slot_index, tool_id) "
                                      "VALUES (?, ?, ?)"));
            for (int i = 0; i < static_cast<int>(equippedTools.size()); ++i) {
                pstmtIns->setInt64(1, userId);
                pstmtIns->setInt(2, i);
                pstmtIns->setInt(3, equippedTools[i]);
                pstmtIns->executeUpdate();
            }
        }

        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveEquippedTools Error: " << e.what() << std::endl;
        return false;
    }
}

// =============================================================
// 일일 던전 DAO 함수들
// =============================================================

bool UserDAO::LoadDailyDungeon(sql::Connection* con, int64_t userId, DailyDungeonProgress& outData) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT dungeon_type, clear_count, DATE_FORMAT(last_clear_date, '%Y-%m-%d') as lcd "
                                  "FROM user_daily_dungeon WHERE user_id = ?"));
        pstmt->setInt64(1, userId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        while (res->next()) {
            int32_t type = res->getInt("dungeon_type");
            int32_t count = res->getInt("clear_count");
            std::string date = res->getString("lcd");

            if (type == 0) {
                outData.creditClearCount = count;
            } else if (type == 1) {
                outData.toolClearCount = count;
            }
            if (!date.empty()) {
                outData.lastClearDate = date;
            }
        }
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] LoadDailyDungeon Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::SaveDailyDungeonClear(sql::Connection* con, int64_t userId, int32_t dungeonType, int32_t newClearCount,
                                    const std::string& dateStr) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
            "INSERT INTO user_daily_dungeon (user_id, dungeon_type, clear_count, last_clear_date) "
            "VALUES (?, ?, ?, ?) "
            "ON DUPLICATE KEY UPDATE clear_count = ?, last_clear_date = ?"));
        pstmt->setInt64(1, userId);
        pstmt->setInt(2, dungeonType);
        pstmt->setInt(3, newClearCount);
        pstmt->setString(4, dateStr);
        pstmt->setInt(5, newClearCount);
        pstmt->setString(6, dateStr);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveDailyDungeonClear Error: " << e.what() << std::endl;
        return false;
    }
}

// =============================================================
// 악명 시스템 DAO 함수들
// =============================================================

bool UserDAO::LoadUserSkills(sql::Connection* con, int64_t userId, std::vector<int>& outSkills) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT skill_id FROM user_skills WHERE user_id = ?"));
        pstmt->setInt64(1, userId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        while (res->next()) {
            outSkills.push_back(res->getInt("skill_id"));
        }
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] LoadUserSkills Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::AddUserSkill(sql::Connection* con, int64_t userId, int skillId) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT IGNORE INTO user_skills (user_id, skill_id) VALUES (?, ?)"));
        pstmt->setInt64(1, userId);
        pstmt->setInt(2, skillId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] AddUserSkill Error: " << e.what() << std::endl;
        return false;
    }
}

// =============================================================
// 크루 기부 DAO 함수들
// =============================================================

bool UserDAO::SaveCrewDonation(sql::Connection* con, int32_t crewId, int32_t crewLevel, int64_t crewExp,
                               int64_t totalDonations) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE crews SET crew_level = ?, crew_exp = ?, total_donations = ? WHERE id = ?"));
        pstmt->setInt(1, crewLevel);
        pstmt->setInt64(2, crewExp);
        pstmt->setInt64(3, totalDonations);
        pstmt->setInt(4, crewId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveCrewDonation Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::SaveUserTotalDonated(sql::Connection* con, int64_t userId, int64_t totalDonated) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET total_donated = ? WHERE id = ?"));
        pstmt->setInt64(1, totalDonated);
        pstmt->setInt64(2, userId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveUserTotalDonated Error: " << e.what() << std::endl;
        return false;
    }
}

int64_t UserDAO::LoadUserTotalDonated(sql::Connection* con, int64_t userId) {
    if (!con) return 0;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT IFNULL(total_donated, 0) as td FROM users WHERE id = ?"));
        pstmt->setInt64(1, userId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        if (res->next()) {
            return res->getInt64("td");
        }
        return 0;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] LoadUserTotalDonated Error: " << e.what() << std::endl;
        return 0;
    }
}

bool UserDAO::SaveInfamyFormat(sql::Connection* con, int64_t userId, int32_t newInfamyLevel, int64_t newInfamyPoints,
                               int32_t startLevel) {
    if (!con) return false;

    try {
        con->setAutoCommit(false);

        // 1. users: 크레딧 초기화, 레벨/경험치 리셋, 악명 레벨/포인트 갱신
        std::unique_ptr<sql::PreparedStatement> pstmt1(
            con->prepareStatement("UPDATE users SET credits = 0, level = ?, exp = 0, "
                                  "infamy_level = ?, infamy_points = ? WHERE id = ?"));
        pstmt1->setInt(1, startLevel);
        pstmt1->setInt(2, newInfamyLevel);
        pstmt1->setInt64(3, newInfamyPoints);
        pstmt1->setInt64(4, userId);
        pstmt1->executeUpdate();

        // 2. user_hardware: 하드웨어 초기화
        std::unique_ptr<sql::PreparedStatement> pstmt2(
            con->prepareStatement("UPDATE user_hardware SET cpu_level = 1, ram_level = 1, network_level = 1 "
                                  "WHERE user_id = ?"));
        pstmt2->setInt64(1, userId);
        pstmt2->executeUpdate();

        // 3. user_megacorp: 진행도 초기화
        std::unique_ptr<sql::PreparedStatement> pstmt3(
            con->prepareStatement("UPDATE user_megacorp SET current_stage_id = 7001, max_cleared_id = 0, "
                                  "entry_time = NULL, total_credit_per_sec = 0.0 WHERE user_id = ?"));
        pstmt3->setInt64(1, userId);
        pstmt3->executeUpdate();

        // 4. user_equipped_tools: 장착 해제 (보유 툴은 유지)
        std::unique_ptr<sql::PreparedStatement> pstmt4(
            con->prepareStatement("DELETE FROM user_equipped_tools WHERE user_id = ?"));
        pstmt4->setInt64(1, userId);
        pstmt4->executeUpdate();

        con->commit();
        con->setAutoCommit(true);
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveInfamyFormat Error: " << e.what() << std::endl;
        try {
            con->rollback();
            con->setAutoCommit(true);
        } catch (...) {
        }
        return false;
    }
}

// =============================================================
// 크루 관리 DAO 함수들
// =============================================================

bool UserDAO::SaveCrewNotice(sql::Connection* con, int32_t crewId, const std::string& notice) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE crews SET notice = ? WHERE id = ?"));
        pstmt->setString(1, notice);
        pstmt->setInt(2, crewId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveCrewNotice Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::UpdateUserCrewRole(sql::Connection* con, uint64_t userId, int32_t role) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET crew_role = ? WHERE id = ?"));
        pstmt->setInt(1, role);
        pstmt->setUInt64(2, userId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] UpdateUserCrewRole Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::UpdateCrewLeader(sql::Connection* con, int32_t crewId, uint64_t newLeaderUid) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE crews SET leader_uid = ? WHERE id = ?"));
        pstmt->setUInt64(1, newLeaderUid);
        pstmt->setInt(2, crewId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] UpdateCrewLeader Error: " << e.what() << std::endl;
        return false;
    }
}

// ===== 크루 가입 신청 =====

std::vector<PendingRequestData> UserDAO::LoadCrewPendingRequests(sql::Connection* con, int32_t crewId) {
    std::vector<PendingRequestData> result;
    if (!con) return result;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT p.player_uid, IFNULL(u.username, 'Unknown') as nickname, "
                                  "IFNULL(u.level, 1) as level, IFNULL(u.infamy_level, 0) as infamy_level "
                                  "FROM crew_pending_requests p "
                                  "LEFT JOIN users u ON p.player_uid = u.id "
                                  "WHERE p.crew_id = ? ORDER BY p.requested_at ASC"));
        pstmt->setInt(1, crewId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());

        while (res->next()) {
            PendingRequestData data;
            data.playerId = res->getUInt64("player_uid");
            data.nickname = res->getString("nickname");
            data.level = res->getInt("level");
            data.infamyLevel = res->getInt("infamy_level");
            result.push_back(data);
        }
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] LoadCrewPendingRequests Error: " << e.what() << std::endl;
    }
    return result;
}

bool UserDAO::AddCrewPendingRequest(sql::Connection* con, int32_t crewId, uint64_t playerUid) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT IGNORE INTO crew_pending_requests (crew_id, player_uid) VALUES (?, ?)"));
        pstmt->setInt(1, crewId);
        pstmt->setUInt64(2, playerUid);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] AddCrewPendingRequest Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::RemoveCrewPendingRequest(sql::Connection* con, int32_t crewId, uint64_t playerUid) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("DELETE FROM crew_pending_requests WHERE crew_id = ? AND player_uid = ?"));
        pstmt->setInt(1, crewId);
        pstmt->setUInt64(2, playerUid);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] RemoveCrewPendingRequest Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::RemoveAllCrewPendingRequests(sql::Connection* con, int32_t crewId) {
    if (!con) return false;

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("DELETE FROM crew_pending_requests WHERE crew_id = ?"));
        pstmt->setInt(1, crewId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] RemoveAllCrewPendingRequests Error: " << e.what() << std::endl;
        return false;
    }
}

// ===== 업적 시스템 =====

bool UserDAO::LoadUserAchievements(sql::Connection* con, int64_t userId, std::vector<int>& out) {
    if (!con) return false;
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT achievement_id FROM user_achievements WHERE user_id = ?"));
        pstmt->setInt64(1, userId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        while (res->next()) {
            out.push_back(res->getInt("achievement_id"));
        }
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] LoadUserAchievements Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::SaveUserAchievement(sql::Connection* con, int64_t userId, int achievementId) {
    if (!con) return false;
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT IGNORE INTO user_achievements (user_id, achievement_id) VALUES (?, ?)"));
        pstmt->setInt64(1, userId);
        pstmt->setInt(2, achievementId);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveUserAchievement Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::LoadUserCounters(sql::Connection* con, int64_t userId,
                               std::vector<std::pair<std::string, int64_t>>& out) {
    if (!con) return false;
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("SELECT counter_key, counter_value FROM user_counters WHERE user_id = ?"));
        pstmt->setInt64(1, userId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        while (res->next()) {
            out.emplace_back(res->getString("counter_key"), res->getInt64("counter_value"));
        }
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] LoadUserCounters Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::SaveUserCounter(sql::Connection* con, int64_t userId, const std::string& key, int64_t value) {
    if (!con) return false;
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("INSERT INTO user_counters (user_id, counter_key, counter_value) VALUES (?, ?, ?) "
                                  "ON DUPLICATE KEY UPDATE counter_value = ?"));
        pstmt->setInt64(1, userId);
        pstmt->setString(2, key);
        pstmt->setInt64(3, value);
        pstmt->setInt64(4, value);
        pstmt->executeUpdate();
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] SaveUserCounter Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::UpdateNickname(sql::Connection* con, int64_t userId, const std::string& newNickname) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET username = ? WHERE id = ?"));
        pstmt->setString(1, newNickname);
        pstmt->setInt64(2, userId);

        int updatedRows = pstmt->executeUpdate();

        return updatedRows > 0;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] UpdateNickname Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::UpdateProfileIcon(sql::Connection* con, int64_t userId, int32_t newIconId) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(
            con->prepareStatement("UPDATE users SET icon_id = ? WHERE id = ?"));
        pstmt->setInt64(1, newIconId);
        pstmt->setInt64(2, userId);

        int updatedRows = pstmt->executeUpdate();

        return updatedRows > 0;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] UpdateIconId Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::SaveUserDia(sql::Connection* con, int64_t userId, int64_t dia) {
    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement("UPDATE users SET dia = ? WHERE id = ?"));
        pstmt->setInt64(1, dia);
        pstmt->setInt64(2, userId);

        int updatedRows = pstmt->executeUpdate();

        return updatedRows > 0;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] Updatedia Error: " << e.what() << std::endl;
        return false;
    }
}

bool UserDAO::DeleteUserByAuthKey(sql::Connection* con, const std::string& authType, const std::string& authKey,
                                  int64_t& outUserId) {
    if (!con) return false;
    outUserId = 0;

    try {
        // 1. auth_key로 userId 조회
        std::unique_ptr<sql::PreparedStatement> sel(
            con->prepareStatement("SELECT user_id FROM user_auth WHERE auth_type = ? AND auth_key = ?"));
        sel->setString(1, authType);
        sel->setString(2, authKey);
        std::unique_ptr<sql::ResultSet> rs(sel->executeQuery());

        if (!rs->next()) return false;
        outUserId = rs->getInt64("user_id");

        // 2. users 삭제 (ON DELETE CASCADE → 연관 테이블 자동 삭제)
        std::unique_ptr<sql::PreparedStatement> del(con->prepareStatement("DELETE FROM users WHERE id = ?"));
        del->setInt64(1, outUserId);

        return del->executeUpdate() > 0;
    } catch (sql::SQLException& e) {
        std::cerr << "[UserDAO] DeleteUserByAuthKey Error: " << e.what() << std::endl;
        return false;
    }
}