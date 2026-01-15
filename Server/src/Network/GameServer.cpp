#include "GameServer.h"
#include "Session.h"
#include <memory>

GameServer::GameServer(boost::asio::io_context& io_context, short port)
    : acceptor_(io_context, tcp::endpoint(tcp::v4(), port)) {
    DoAccept();
}

void GameServer::DoAccept() {
    boost::asio::io_context& io_context = static_cast<boost::asio::io_context&>(acceptor_.get_executor().context());
    auto new_session = std::make_shared<Session>(io_context);

    acceptor_.async_accept(new_session->Socket(),
        [this, new_session](boost::system::error_code ec) {
            if (!ec) {
                new_session->Start();
            }
            DoAccept();
        });
}

//test