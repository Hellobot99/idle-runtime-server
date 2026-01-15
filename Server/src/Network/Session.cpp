#include "Session.h"
#include <iostream>
#include "../Gen/Protocol.pb.h"

Session::Session(boost::asio::io_context& io_context)
    : socket_(io_context) {
}

tcp::socket& Session::Socket() {
    return socket_;
}

void Session::Start() {
    std::cout << "[Session] Client Connected!" << std::endl;
    ReadHeader();
}

void Session::ReadHeader() {
    auto self(shared_from_this());
    boost::asio::async_read(socket_, boost::asio::buffer(&header_, sizeof(PacketHeader)),
        [this, self](boost::system::error_code ec, std::size_t /*length*/) {
            if (!ec) {
                ReadBody();
            } else {
                std::cout << "[Session] Disconnected" << std::endl;
            }
        });
}

void Session::ReadBody() {
    auto self(shared_from_this());
    int bodySize = header_.size - sizeof(PacketHeader);
    bodyBuffer_.resize(bodySize);

    boost::asio::async_read(socket_, boost::asio::buffer(bodyBuffer_),
        [this, self](boost::system::error_code ec, std::size_t /*length*/) {
            if (!ec) {
                HandlePacket();
                ReadHeader();
            }
        });
}

void Session::HandlePacket() {
    if (header_.id == 1) { // C_Login
        Protocol::C_Login pkt;
        if (pkt.ParseFromArray(bodyBuffer_.data(), bodyBuffer_.size())) {
            std::cout << ">>> Login Request: " << pkt.user_id() << std::endl;
            SendLoginResponse();
        }
    }
}

void Session::SendLoginResponse() {
    Protocol::S_Login res;
    res.set_success(true);
    res.set_player_uid(777);

    int bodySize = res.ByteSizeLong();
    int packetSize = sizeof(PacketHeader) + bodySize;

    auto sendBuffer = std::make_shared<std::vector<char>>(packetSize);

    PacketHeader* header = reinterpret_cast<PacketHeader*>(sendBuffer->data());
    header->size = packetSize;
    header->id = 2;

    res.SerializeToArray(sendBuffer->data() + sizeof(PacketHeader), bodySize);

    auto self(shared_from_this());
    boost::asio::async_write(socket_, boost::asio::buffer(*sendBuffer),
        [this, self, sendBuffer](boost::system::error_code ec, std::size_t /*len*/) {
            if(!ec) std::cout << "<<< Sent Login Response" << std::endl;
        });
}