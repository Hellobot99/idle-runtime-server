#include <signal.h>
#include <unistd.h>

#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

#include "Config/ConfigManager.h"
#include "Game/GameLogic.h"
#include "Game/Object/RoomManager.h"
#include "Game/Object/User.h"         // [추가] 유저 객체
#include "Game/Object/UserManager.h"  // [추가] 유저 관리자
#include "Network/Server.h"

Server* g_Server = nullptr;

void ProcessConsoleCommand(const std::string& line);

int main() {
    try {
        // 1. Config 로드
        if (!ConfigManager::Instance().Initialize("config.ini")) {
            std::cerr << "Warning: Failed to load config.ini, using default values" << std::endl;
        }

        auto& config = ConfigManager::Instance();

        // 2. 서버 생성 (config에서 스레드 수 읽기)
        g_Server = new Server(config.GetIOThreads(), config.GetLogicThreads());

        // 3. 서버 시작 (config에서 포트 읽기)
        uint16_t port = config.GetServerPort();
        if (g_Server->Start(port)) {
            std::cout << "Server Started on port " << port << std::endl;
            std::cout
                << "Type '/room', '/users', '/notice [msg]', '/credit [nick] [amt]', '/level [nick] [lv]', '/quit'"
                << std::endl;

            if (isatty(STDIN_FILENO)) {
                // 터미널 모드: 콘솔 명령 입력 대기
                while (true) {
                    std::cout << "Server> " << std::flush;

                    std::string line;
                    if (!std::getline(std::cin, line)) break;

                    if (line.empty()) continue;

                    ProcessConsoleCommand(line);

                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
            } else {
                // Docker/데몬 모드: SIGTERM 대기
                std::cout << "[Server] Running in daemon mode (no TTY)" << std::endl;
                sigset_t waitset;
                sigemptyset(&waitset);
                sigaddset(&waitset, SIGTERM);
                sigaddset(&waitset, SIGINT);
                sigprocmask(SIG_BLOCK, &waitset, nullptr);
                int sig;
                sigwait(&waitset, &sig);
                std::cout << "[Server] Received signal " << sig << ", shutting down..." << std::endl;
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

    if (cmd == "/quit" || cmd == "/exit") {
        std::cout << "[Server] Shutting down..." << std::endl;
        _exit(0);
    }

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

    // [추가] 크레딧 조작 명령어
    else if (cmd == "/credit") {
        std::string nickname;
        uint64_t amount;

        // 닉네임과 금액 파싱
        ss >> nickname >> amount;

        if (nickname.empty()) {
            std::cout << "Usage: /credit [nickname] [amount]" << std::endl;
            return;
        }

        auto user = logic->GetUserManager()->FindUserByNickname(nickname);
        if (user) {
            user->SetCredits(amount);
            std::cout << "[Success] Set " << nickname << "'s credit to " << amount << std::endl;

            // 유저에게 알림 전송 (S_Notice 활용)
            Protocol::S_Notice pkt;
            pkt.set_notice_text("Admin changed your credits to " + std::to_string(amount));
            pkt.set_notice_type(0);
            user->Send(Protocol::PacketId::S_NOTICE, pkt);
        } else {
            std::cout << "[Error] User not found: " << nickname << std::endl;
        }
    }

    // [추가] 레벨 조작 명령어
    else if (cmd == "/level" || cmd == "/lv") {
        std::string nickname;
        int32_t level;

        // 닉네임과 레벨 파싱
        ss >> nickname >> level;

        if (nickname.empty()) {
            std::cout << "Usage: /level [nickname] [level]" << std::endl;
            return;
        }

        auto user = logic->GetUserManager()->FindUserByNickname(nickname);
        if (user) {
            user->SetLevel(level);
            std::cout << "[Success] Set " << nickname << "'s level to " << level << std::endl;

            // 유저에게 알림 전송
            Protocol::S_Notice pkt;
            pkt.set_notice_text("Admin changed your level to " + std::to_string(level));
            pkt.set_notice_type(0);
            user->Send(Protocol::PacketId::S_NOTICE, pkt);
        } else {
            std::cout << "[Error] User not found: " << nickname << std::endl;
        }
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
    } else {
        std::cout << "Unknown Command. Try: /room, /users, /credit, /level, /notice, /quit" << std::endl;
    }
}