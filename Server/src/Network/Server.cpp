#include "Server.h"

#include <iostream>

#include "Config/ConfigManager.h"
#include "../Game/GameLogic.h"
#include "../Logging/LogManager.h"
#include "../Persistence/PersistenceManager.h"

// 정적 멤버 변수 정의 (필요시)
ThreadSafeQueue<std::unique_ptr<ICommand>> Server::s_gltInputQueue;

Server::Server(int ioThreadCount, int dbThreadCount)
    : io_thread_count_(ioThreadCount),
      acceptor_(io_context_)  // Acceptor 초기화
{
    auto& config = ConfigManager::Instance();

    // DB 및 Redis 연결 (config에서 읽기)
    std::string dbConnStr = config.GetDBConnectionString();
    std::string redisHost = config.GetRedisHost();
    PersistenceManager::Instance().Initialize(dbConnStr, redisHost);

    // LogManager 초기화 (밸런스 모니터링)
    LogManager::Instance().Initialize(dbConnStr);

    // [변경 2] GameLogic 생성 시 persistence 포인터 전달 제거
    // GameLogic 내부에서도 PersistenceManager::Instance()를 직접 호출해서 쓰면 됩니다.
    gameLogic_ = std::make_unique<GameLogic>(Server::GetGLTInputQueue());
    gameLogic_->Initialize();
}

Server::~Server() {
    Stop();
}

bool Server::Start(uint16_t port) {
    try {
        // 1. Acceptor 설정
        tcp::endpoint endpoint(tcp::v4(), port);
        acceptor_.open(endpoint.protocol());
        acceptor_.set_option(tcp::acceptor::reuse_address(true));
        acceptor_.bind(endpoint);
        acceptor_.listen();

        std::cout << "[Server] Listening on port " << port << "..." << std::endl;

        // 2. 비동기 Accept 시작
        DoAccept();

        // 3. IO 스레드 풀 가동
        io_threads_.reserve(io_thread_count_);
        for (int i = 0; i < io_thread_count_; ++i) {
            io_threads_.emplace_back([this]() { io_context_.run(); });
        }

        // 4. 게임 로직 스레드 실행
        gameLogicThread_ = std::thread(&GameLogic::Run, gameLogic_.get());

        // 5. Redis Pub/Sub 시작 (g_Server 초기화 완료 후)
        PersistenceManager::Instance().StartPubSub();

        return true;
    } catch (std::exception& e) {
        std::cerr << "[Error] Server Start Failed: " << e.what() << std::endl;
        return false;
    }
}

std::shared_ptr<ClientSession> Server::GetSession(uint32_t sessionId) {
    std::lock_guard<std::mutex> lock(sessionMutex_);
    auto it = sessions_.find(sessionId);
    if (it != sessions_.end()) {
        return it->second;
    }
    return nullptr;
}

void Server::DoAccept() {
    uint32_t newId = nextSessionId_.fetch_add(1);
    auto session = std::make_shared<ClientSession>(io_context_, newId);

    acceptor_.async_accept(session->Socket(), [this, session](boost::system::error_code ec) {
        if (!ec) {
            std::cout << "[Server] New Client Connected! ID: " << session->GetSessionId() << std::endl;

            {
                std::lock_guard<std::mutex> lock(sessionMutex_);
                sessions_.emplace(session->GetSessionId(), session);
            }

            session->Start();
        } else {
            std::cout << "[Error] Accept Failed: " << ec.message() << std::endl;
        }

        DoAccept();
    });
}

void Server::Stop() {
    if (isStopped_) return;
    isStopped_ = true;

    // 1. 네트워크 종료
    io_context_.stop();

    for (auto& t : io_threads_) {
        if (t.joinable()) t.join();
    }
    io_threads_.clear();

    // 2. 게임 로직 종료
    if (gameLogic_) gameLogic_->Stop();
    if (gameLogicThread_.joinable()) gameLogicThread_.join();

    // [변경 3] PersistenceManager 종료 (싱글톤 호출)
    PersistenceManager::Instance().Stop();

    std::cout << "[Server] Stopped." << std::endl;
}

// ---------------------------------------------------------

ThreadSafeQueue<std::unique_ptr<ICommand>>& Server::GetGLTInputQueue() {
    return s_gltInputQueue;
}

void Server::RemoveSession(uint32_t sessionId) {
    std::lock_guard<std::mutex> lock(sessionMutex_);
    sessions_.erase(sessionId);
}

bool Server::IsUserConnected(const std::string& username) {
    std::lock_guard<std::mutex> lock(sessionMutex_);
    for (auto& pair : sessions_) {
        if (pair.second && pair.second->GetName() == username) {
            return true;
        }
    }
    return false;
}

void Server::Broadcast(uint16_t id, const google::protobuf::Message& msg) {
    // 1. 세션 목록을 건드려야 하니 문을 잠급니다 (Thread-Safe)
    std::lock_guard<std::mutex> lock(sessionMutex_);

    // 2. 모든 세션을 순회하며 전송
    for (auto& pair : sessions_) {
        auto session = pair.second;

        // 로그인한 유저에게만 보내고 싶다면 조건 추가 가능
        // if (session->GetPlayerId() == 0) continue;

        if (session && session->Socket().is_open()) {
            session->Send(id, msg);
        }
    }
}