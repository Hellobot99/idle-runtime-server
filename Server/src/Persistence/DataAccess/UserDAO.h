#pragma once
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include <mysql_connection.h>

#include <vector>

#include "../../Utils/Common.h"

class UserDAO {
   public:
    struct UserLoginInfo {
        int64_t userId;
        std::string nickname;
        int32_t crewId;
    };

    struct UserAuthinfo {
        int64_t userId;
        std::string nickname;
        int32_t crewId;
        std::string authType;
        std::string authKey;
    };

    static UserLoginInfo FindUserByAuthKey(sql::Connection* con, const std::string& authType,
                                           const std::string& authKey);

    static std::vector<UserDAO::UserAuthinfo> LoadAllUserAuth(sql::Connection* con);

    static int64_t CreateUser(sql::Connection* con, const std::string& authType, const std::string& authKey,
                              const std::string& defaultUsername);

    static int32_t CreateCrew(sql::Connection* con, const std::string& name, uint64_t leaderUid,
                              const std::string& notice);

    static bool DeleteCrew(sql::Connection* con, int32_t crewId);
    static bool UpdateUserCrewId(sql::Connection* con, uint64_t userId, int32_t crewId);
    static bool RemoveCrewMember(sql::Connection* con, uint64_t userId);

    static std::vector<CrewData> LoadAllCrews(sql::Connection* con);

    static bool LoadFullPlayerData(sql::Connection* con, int64_t userId, PlayerData& outData);
    static bool SaveHardware(sql::Connection* con, int64_t userId, const HardwareInfo& hw);
    static bool SaveUserCredits(sql::Connection* con, int64_t userId, uint64_t credits);
    static bool SaveUserCreditsAndTime(sql::Connection* con, int64_t userId, uint64_t credits, int64_t lastCpsCalcTime);
    static bool SaveUserLevelExp(sql::Connection* con, int64_t userId, int32_t level, int64_t exp);
    static bool SaveLastLogoutTime(sql::Connection* con, int64_t userId, int64_t logoutTime);

    // ===== 메가코프 관련 =====
    static bool LoadMegaCorpProgress(sql::Connection* con, int64_t userId, MegaCorpProgress& outData);
    static bool SaveMegaCorpProgress(sql::Connection* con, int64_t userId, const MegaCorpProgress& data);
    static bool UpdateMegaCorpEntryTime(sql::Connection* con, int64_t userId, int64_t entryTime);
    static bool UpdateMegaCorpClear(sql::Connection* con, int64_t userId, int32_t clearedId, int32_t nextStageId,
                                    double addCreditPerSec);

    // ===== 툴 시스템 =====
    static bool LoadUserTools(sql::Connection* con, int64_t userId, std::vector<int>& outOwned,
                              std::vector<int>& outEquipped);
    static bool AddUserTool(sql::Connection* con, int64_t userId, int toolId);
    static bool RemoveUserTool(sql::Connection* con, int64_t userId, int toolId);
    static bool SaveEquippedTools(sql::Connection* con, int64_t userId, const std::vector<int>& equippedTools);

    // ===== 일일 던전 =====
    static bool LoadDailyDungeon(sql::Connection* con, int64_t userId, DailyDungeonProgress& outData);
    static bool SaveDailyDungeonClear(sql::Connection* con, int64_t userId, int32_t dungeonType, int32_t newClearCount,
                                      const std::string& dateStr);

    // ===== 악명 시스템 =====
    static bool LoadUserSkills(sql::Connection* con, int64_t userId, std::vector<int>& outSkills);
    static bool AddUserSkill(sql::Connection* con, int64_t userId, int skillId);
    static bool SaveInfamyFormat(sql::Connection* con, int64_t userId, int32_t newInfamyLevel, int64_t newInfamyPoints,
                                 int32_t startLevel);

    // ===== 크루 기부 =====
    static bool SaveCrewDonation(sql::Connection* con, int32_t crewId, int32_t crewLevel, int64_t crewExp,
                                 int64_t totalDonations);
    static bool SaveUserTotalDonated(sql::Connection* con, int64_t userId, int64_t totalDonated);
    static int64_t LoadUserTotalDonated(sql::Connection* con, int64_t userId);

    // ===== 크루 관리 =====
    static bool SaveCrewNotice(sql::Connection* con, int32_t crewId, const std::string& notice);
    static bool UpdateUserCrewRole(sql::Connection* con, uint64_t userId, int32_t role);
    static bool UpdateCrewLeader(sql::Connection* con, int32_t crewId, uint64_t newLeaderUid);

    // ===== 크루 가입 신청 =====
    static std::vector<PendingRequestData> LoadCrewPendingRequests(sql::Connection* con, int32_t crewId);
    static bool AddCrewPendingRequest(sql::Connection* con, int32_t crewId, uint64_t playerUid);
    static bool RemoveCrewPendingRequest(sql::Connection* con, int32_t crewId, uint64_t playerUid);
    static bool RemoveAllCrewPendingRequests(sql::Connection* con, int32_t crewId);

    // ===== 업적 시스템 =====
    static bool LoadUserAchievements(sql::Connection* con, int64_t userId, std::vector<int>& out);
    static bool SaveUserAchievement(sql::Connection* con, int64_t userId, int achievementId);
    static bool LoadUserCounters(sql::Connection* con, int64_t userId,
                                 std::vector<std::pair<std::string, int64_t>>& out);
    static bool SaveUserCounter(sql::Connection* con, int64_t userId, const std::string& key, int64_t value);

    static bool UpdateNickname(sql::Connection* con, int64_t userId, const std::string& newNickname);
    static bool UpdateProfileIcon(sql::Connection* con, int64_t userId, int32_t newIconId);

    static bool SaveUserDia(sql::Connection* con, int64_t userId, int64_t dia);

    static bool DeleteUserByAuthKey(sql::Connection* con, const std::string& authType, const std::string& authKey,
                                    int64_t& outUserId);
};