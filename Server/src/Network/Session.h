#pragma once
#include <boost/asio.hpp>
#include <memory>
#include <vector>
#include "PacketHeader.h"

using boost::asio::ip::tcp;

class Session : public std::enable_shared_from_this<Session> {
public:
    Session(boost::asio::io_context& io_context);
    tcp::socket& Socket();
    void Start();

private:
    void ReadHeader();
    void ReadBody();
    void HandlePacket();
    void SendLoginResponse();

    tcp::socket socket_;
    PacketHeader header_;
    std::vector<char> bodyBuffer_;
};