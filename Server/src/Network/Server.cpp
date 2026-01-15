#include "Server.h"
#include "../Game/GameLogic.h"
//#include "Persistence.h"
#include <iostream>

//ThreadSafeQueue<std::unique_ptr<ICommand>> Server::s_gltInputQueue;

Server::Server(int ioThreadCount, int dbThreadCount)
    : io_thread_count_(ioThreadCount),
      acceptor_(io_context_) // Acceptor 초기화 (아직 open은 안 함)
{
    // DB 및 게임 로직 초기화 (기존과 동일)
    persistence_ = std::make_unique<Persistence>(dbThreadCount);
    gameLogic_ = std::make_unique<GameLogic>(Server::GetGLTInputQueue(), roomManager_, *persistence_);
}

Server::~Server()
{
    Stop();
}

bool Server::Start(uint16_t port)
{
    try {
        // 1. Acceptor 설정 (기존의 socket(), bind(), listen() 과정)
        tcp::endpoint endpoint(tcp::v4(), port);
        acceptor_.open(endpoint.protocol());
        acceptor_.set_option(tcp::acceptor::reuse_address(true));
        acceptor_.bind(endpoint);
        acceptor_.listen();

        std::cout << "[Server] Listening on port " << port << "..." << std::endl;

        // 2. 비동기 Accept 시작
        DoAccept();

        // 3. IO 스레드 풀 가동 (기존 IOCPWorker 스레드 대체)
        // io_context.run()을 호출하면 이 스레드들이 워커가 됩니다.
        io_threads_.reserve(io_thread_count_);
        for (int i = 0; i < io_thread_count_; ++i)
        {
            io_threads_.emplace_back([this]() {
                io_context_.run();
            });
        }

        // 4. 게임 로직 스레드 실행 (기존과 동일)
        gameLogicThread_ = std::thread(&GameLogic::Run, gameLogic_.get());

        return true;
    }
    catch (std::exception& e) {
        std::cerr << "[Error] Server Start Failed: " << e.what() << std::endl;
        return false;
    }
}

void Server::DoAccept()
{
    // 1. 새 세션 생성 (io_context 전달)
    // 주의: 아직 ClientSession 생성자를 안 고쳤으므로 여기서 에러가 날 수 있음. 
    // 다음 단계에서 ClientSession::ClientSession(io_context&)로 고쳐야 함.
    uint32_t newId = nextSessionId_.fetch_add(1);
    auto session = std::make_shared<ClientSession>(io_context_, newId);

    // 2. 비동기 Accept 요청
    acceptor_.async_accept(session->Socket(),
        [this, session](boost::system::error_code ec) {
            if (!ec) {
                // 연결 성공
                std::cout << "[Server] New Client Connected! ID: " << session->GetSessionId() << std::endl;

                // 세션 매니저에 등록
                {
                    std::lock_guard<std::mutex> lock(sessionMutex_);
                    sessions_.emplace(session->GetSessionId(), session);
                }

                // 세션 시작 (Recv 대기)
                session->Start();
            }
            else {
                std::cout << "[Error] Accept Failed: " << ec.message() << std::endl;
            }

            // 3. 다음 연결을 받기 위해 재귀 호출 (무한 루프 역할)
            DoAccept();
        });
}

void Server::Stop()
{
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

    // 3. DB 종료
    if (persistence_) persistence_->Stop();

    std::cout << "[Server] Stopped." << std::endl;
}

// ---------------------------------------------------------
// 아래 Getter/Setter는 기존 로직 유지
// ---------------------------------------------------------

ThreadSafeQueue<std::unique_ptr<ICommand>>& Server::GetGLTInputQueue()
{
    return s_gltInputQueue;
}

void Server::RemoveSession(uint32_t sessionId)
{
    std::lock_guard<std::mutex> lock(sessionMutex_);
    sessions_.erase(sessionId);
}

std::shared_ptr<ClientSession> Server::GetSession(uint32_t id)
{
    std::lock_guard<std::mutex> lock(sessionMutex_);
    auto it = sessions_.find(id);
    if (it == sessions_.end()) return nullptr;
    return it->second;
}

bool Server::IsUserConnected(const std::string& username)
{
    std::lock_guard<std::mutex> lock(sessionMutex_);
    for (auto& pair : sessions_) {
        if (pair.second && pair.second->GetName() == username) {
            return true;
        }
    }
    return false;
}