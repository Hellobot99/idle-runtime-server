// src/main.cpp
#include <iostream>
#include <boost/asio.hpp>
#include "Network/GameServer.h"

int main()
{
    try {
        boost::asio::io_context io_context;
        
        // 7777번 포트에서 서버 시작
        GameServer server(io_context, 7777);
        
        std::cout << "🚀 Game Server Started on port 7777..." << std::endl;
        
        io_context.run(); // 무한 루프 (서버 실행)
    }
    catch (std::exception& e) {
        std::cerr << "Exception: " << e.what() << "\n";
    }

    return 0;
}