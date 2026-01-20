#pragma once
#include <mysql_connection.h>
#include <cppconn/prepared_statement.h>
#include <cppconn/resultset.h>
#include "../../Utils/Common.h"

class UserDAO {
public:
    // 유저 정보와 하드웨어 정보를 한 번에 로드
    static bool LoadFullPlayerData(sql::Connection* con, int64_t userId, PlayerData& outData);

    // 하드웨어 성장 정보 저장 (존재하면 Update, 없으면 Insert)
    static bool SaveHardware(sql::Connection* con, int64_t userId, const HardwareInfo& hw);
};