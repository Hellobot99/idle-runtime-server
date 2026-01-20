#pragma once
#include <mysql_connection.h>
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include "../../Utils/Common.h"

class UserDAO {
public:
    static std::pair<int64_t, std::string> FindUserByAuthKey(sql::Connection* con, const std::string& authType, const std::string& authKey);

    static int64_t CreateUser(sql::Connection* con, const std::string& authType, const std::string& authKey, const std::string& defaultUsername);

    static bool LoadFullPlayerData(sql::Connection* con, int64_t userId, PlayerData& outData);
    static bool SaveHardware(sql::Connection* con, int64_t userId, const HardwareInfo& hw);
};