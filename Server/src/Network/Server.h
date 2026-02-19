#pragma once

#include <atomic>
#include <boost/asio.hpp>
#include <unordered_map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <vector>

#include "../Game/Object/RoomManager.h"
#include "../Utils/ThreadSafeQueue.h"
#include "ClientSession.h"
#include "Command.h"

using boost::asio::ip::tcp;

class GameLogic;
class RoomManager;
class ClientSession;

class Server {
   public:
    Server(int ioThreadCount);
    ~Server();

    bool Start(uint16_t port);
    void Stop();

    static ThreadSafeQueue<std::unique_ptr<ICommand>>& GetGLTInputQueue();

    GameLogic* GetGameLogic() {
        return gameLogic_.get();
    }
    RoomManager& GetRoomManager() {
        return roomManager_;
    }

    void RemoveSession(uint32_t sessionId);
    bool IsUserConnected(const std::string& username);
    std::shared_ptr<ClientSession> GetSession(uint32_t sessionId);
    void Broadcast(uint16_t id, const google::protobuf::Message& msg);

   private:
    void DoAccept();

    // 핵심 엔진 (IOCP 핸들 대체)
    boost::asio::io_context io_context_;

    // 연결 수락자 (Listen Socket 대체)
    tcp::acceptor acceptor_;

    // 스레드 풀
    std::vector<std::thread> io_threads_;
    int io_thread_count_;

    RoomManager roomManager_;
    static ThreadSafeQueue<std::unique_ptr<ICommand>> s_gltInputQueue;

    // 게임 로직 스레드
    std::unique_ptr<GameLogic> gameLogic_;
    std::thread gameLogicThread_;

    // 세션 관리
    std::shared_mutex sessionMutex_;
    std::unordered_map<uint32_t, std::shared_ptr<ClientSession>> sessions_;
    std::atomic<uint32_t> nextSessionId_{1};

    bool isStopped_ = false;
};