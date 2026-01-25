#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

#include "Game/GameLogic.h"
#include "Game/Object/RoomManager.h"
#include "Network/Server.h"

Server* g_Server = nullptr;

void ProcessConsoleCommand(const std::string& line);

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

void ProcessConsoleCommand(const std::string& line) {
    std::stringstream ss(line);
    std::string cmd;
    ss >> cmd;

    auto logic = g_Server->GetGameLogic();
    if (!logic) {
        std::cout << "GameLogic not ready." << std::endl;
        return;
    }

    if (cmd == "/room" || cmd == "/rooms") {
        auto pkt = logic->GetRoomManager()->GetRoomListPacket();
        std::cout << "\n=== [Current Room List] ===" << std::endl;
        std::cout << "Total Rooms: " << pkt.rooms_size() << std::endl;
        for (const auto& r : pkt.rooms()) {
            std::cout << "ID: " << r.room_id() << " | Title: " << r.title() << " | Users: " << r.current_count() << "/"
                      << r.max_count() << std::endl;
        }
        std::cout << "===========================\n" << std::endl;

    }

    else if (cmd == "/users" || cmd == "/user") {
        int count = logic->GetUserManager()->GetUserCount();
        std::cout << "\n=== [Current User Stats] ===" << std::endl;
        std::cout << "Online Users (Logged In): " << count << std::endl;

        std::cout << "============================\n" << std::endl;
    }

    else if (cmd == "/notice") {
        std::string msg;
        std::getline(ss, msg);

        if (msg.empty()) {
            std::cout << "Usage: /notice [message]" << std::endl;
            return;
        }

        size_t first = msg.find_first_not_of(' ');
        if (std::string::npos != first) msg = msg.substr(first);

        Protocol::S_Notice pkt;
        pkt.set_notice_text(msg);
        pkt.set_notice_type(0);

        logic->GetUserManager()->Broadcast(Protocol::PacketId::S_NOTICE, pkt);

        std::cout << "[System Notice Sent] " << msg << std::endl;
    } else if (cmd == "/quit" || cmd == "/exit") {
        g_Server->Stop();
        exit(0);
    } else {
        std::cout << "Unknown Command. Try: /room, /users, /notice [msg], /quit" << std::endl;
    }
}