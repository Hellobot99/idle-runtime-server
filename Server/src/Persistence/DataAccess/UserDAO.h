#pragma once
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include <mysql_connection.h>

#include "../../Utils/Common.h"

class UserDAO {
   public:
    struct UserLoginInfo {
        int64_t userId;
        std::string nickname;
        int32_t crewId;
    };

    static UserLoginInfo FindUserByAuthKey(sql::Connection* con, const std::string& authType,
                                           const std::string& authKey);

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
    static bool SaveUserLevelExp(sql::Connection* con, int64_t userId, int32_t level, int64_t exp);
};