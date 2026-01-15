#pragma once

#include <boost/asio.hpp>
#include <vector>
#include <memory>
#include <thread>
#include <mutex>
#include <map>
#include <atomic>
#include "ClientSession.h"
#include "../Game/Object/RoomManager.h"
#include "../Utils/ThreadSafeQueue.h"
#include "Command.h"

using boost::asio::ip::tcp;

class GameLogic;
class Persistence;
class RoomManager;
class ClientSession;

class Server
{
public:
    Server(int ioThreadCount, int dbThreadCount);
    ~Server();

    bool Start(uint16_t port);
    void Stop();

    static ThreadSafeQueue<std::unique_ptr<ICommand>>& GetGLTInputQueue();
    Persistence& GetPersistence() { return *persistence_; }
    void RemoveSession(uint32_t sessionId);
    std::shared_ptr<ClientSession> GetSession(uint32_t id);
    RoomManager& GetRoomManager() { return roomManager_; }
    bool IsUserConnected(const std::string& username);

private:
    void DoAccept();

private:
    // 핵심 엔진 (IOCP 핸들 대체)
    boost::asio::io_context io_context_;
    
    // 연결 수락자 (Listen Socket 대체)
    tcp::acceptor acceptor_;

    // 스레드 풀
    std::vector<std::thread> io_threads_;
    int io_thread_count_;

    RoomManager roomManager_;
    std::unique_ptr<Persistence> persistence_;
    static ThreadSafeQueue<std::unique_ptr<ICommand>> s_gltInputQueue;

    // 게임 로직 스레드
    std::unique_ptr<GameLogic> gameLogic_;
    std::thread gameLogicThread_;

    // 세션 관리
    std::mutex sessionMutex_;
    std::map<uint32_t, std::shared_ptr<ClientSession>> sessions_;
    std::atomic<uint32_t> nextSessionId_{1};

    bool isStopped_ = false;
};