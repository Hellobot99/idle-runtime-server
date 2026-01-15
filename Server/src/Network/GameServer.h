#pragma once
#include <boost/asio.hpp>

using boost::asio::ip::tcp;

class GameServer {
public:
    GameServer(boost::asio::io_context& io_context, short port);

private:
    void DoAccept();
    tcp::acceptor acceptor_;
};