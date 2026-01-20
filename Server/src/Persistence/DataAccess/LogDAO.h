#pragma once
#include <mysql_connection.h>
#include <cppconn/prepared_statement.h>
#include "../../Utils/Common.h" 

class LogDAO {
public:
    static bool InsertChatLog(sql::Connection* con, const ChatLog& log);
};