// src/main.cpp
#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

#include "Game/GameLogic.h"
#include "Game/Object/RoomManager.h"
#include "Network/Server.h"

Server* g_Server = nullptr;

void ProcessConsoleCommand(const std::string& line) {
    std::stringstream ss(line);
    std::string cmd;
    ss >> cmd;

    if (cmd == "/room" || cmd == "/rooms") {
        // 1. 방 리스트 출력
        auto logic = g_Server->GetGameLogic();
        if (!logic) return;

        // RoomManager의 내부 데이터를 가져오려면 접근자가 필요하지만,
        // 여기서는 우리가 만든 GetRoomListPacket을 활용하거나 디버그용 함수를 호출합니다.
        // (RoomManager가 Thread-Safe하므로 안전합니다)
        auto pkt = logic->GetRoomManager()->GetRoomListPacket();

        std::cout << "\n=== [Current Room List] ===" << std::endl;
        std::cout << "Total Rooms: " << pkt.rooms_size() << std::endl;

        for (const auto& r : pkt.rooms()) {
            std::cout << "ID: " << r.room_id() << " | Title: " << r.title() << " | Users: " << r.current_count()
                      << std::endl;
        }
        std::cout << "===========================\n" << std::endl;
    } else if (cmd == "/users" || cmd == "/user") {
        // 2. 접속자 수 출력 (간단 버전)
        // 정확한 리스트를 뽑으려면 Server나 UserManager에 GetUserList() 함수를 만들어야 합니다.
        // 현재는 접속 세션 수만 찍어보겠습니다.
        // Server.h에 GetSessionCount()가 있다고 가정하거나 추가해야 함.
        // std::cout << "Current Connected Sessions: " << g_Server->GetSessionCount() << std::endl;
        std::cout << "기능 구현 필요 (UserManager 접근 필요)" << std::endl;
    } else if (cmd == "/notice") {
        std::string msg;
        std::getline(ss, msg);

        if (msg.empty()) {
            std::cout << "Usage: /notice [message]" << std::endl;
            return;
        }

        // 앞쪽 공백 제거 (Trim)
        size_t first = msg.find_first_not_of(' ');
        if (std::string::npos != first) msg = msg.substr(first);

        auto logic = g_Server->GetGameLogic();
        if (logic) {
            logic->SendGlobalNotice(msg, "NOTICE");
        }
    } else if (cmd == "/quit" || cmd == "/exit") {
        g_Server->Stop();
        exit(0);
    } else {
        std::cout << "Unknown Command. Try: /room, /notice [msg], /quit" << std::endl;
    }
}

int main() {
    try {
        g_Server = new Server(2, 2);

        if (g_Server->Start(7777)) {
            std::cout << "Server Started on port 7777" << std::endl;
            std::cout << "Type '/room', '/notice [msg]', '/quit' to control server." << std::endl;

            while (true) {
                std::cout << "Server> ";

                std::string line;
                if (!std::getline(std::cin, line)) break;

                if (line.empty()) continue;

                ProcessConsoleCommand(line);

                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }

        delete g_Server;
        return 0;
    } catch (std::exception& e) {
        std::cerr << "Exception: " << e.what() << "\n";
    }

    return 0;
}