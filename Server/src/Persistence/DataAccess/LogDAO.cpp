#include "LogDAO.h"
#include <cppconn/exception.h>
#include <iostream>

bool LogDAO::InsertChatLog(sql::Connection* con, const ChatLog& log) {
    if (!con) {
        std::cout << "DEBUG: DB 연결(con)이 NULL임!" << std::endl;
        return false;
    }

    try {
        std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
            "INSERT INTO chat_logs (session_id, room_id, nickname, message) VALUES (?, ?, ?, ?)"
        ));

        pstmt->setInt64(1, log.sessionId);
        pstmt->setInt(2, log.roomId);
        pstmt->setString(3, log.nickname);
        pstmt->setString(4, log.message);

        pstmt->executeUpdate();
        
        return true;
    } catch (sql::SQLException& e) {
        std::cerr << "[LogDAO] InsertChatLog Error: " << e.what() << std::endl;
        return false;
    }
}