#include "ClientSession.h"
#include "Server.h"
#include "Command.h"
#include "PacketHandler.h" // [핵심] 패킷 핸들러 헤더 추가
#include <iostream>
#include "../Gen/Protocol.pb.h"

extern Server* g_Server;

ClientSession::ClientSession(boost::asio::io_context& io_context, uint32_t sessionId)
    : socket_(io_context), strand_(io_context.get_executor()), sessionId_(sessionId)
{
}

ClientSession::~ClientSession()
{
    if (socket_.is_open()) socket_.close();
}

void ClientSession::Start()
{
    ReadHeader();
}

void ClientSession::Disconnect()
{
    if (!socket_.is_open()) return;

    // 연결 종료 시 로그아웃 처리는 여전히 필요함
    if (!name_.empty()) {
        auto cmd = std::make_unique<LogoutCommand>(sessionId_, name_);
        if (g_Server) Server::GetGLTInputQueue().Push(std::move(cmd));
    }

    boost::system::error_code ec;
    socket_.close(ec);
    std::cout << "[Session] Disconnected Client: " << sessionId_ << std::endl;
}

// [1] 비동기 읽기 (헤더)
void ClientSession::ReadHeader()
{
    auto self(shared_from_this());

    boost::asio::async_read(socket_, input_buffer_,
        boost::asio::transfer_exactly(sizeof(PacketHeader)),
        boost::asio::bind_executor(strand_,
            [this, self](boost::system::error_code ec, std::size_t length) {
                if (!ec) {
                    const PacketHeader* header = boost::asio::buffer_cast<const PacketHeader*>(input_buffer_.data());

                    // 헤더 유효성 검사
                    if (header->size < sizeof(PacketHeader) || header->size > 10000) {
                        Disconnect();
                        return;
                    }

                    std::size_t bodySize = header->size - sizeof(PacketHeader);
                    if (bodySize > 0) ReadBody(bodySize);
                    else {
                        // 바디가 없는 패킷 처리
                        ProcessPacket(header, nullptr);
                        input_buffer_.consume(sizeof(PacketHeader));
                        ReadHeader();
                    }
                }
                else {
                    Disconnect();
                }
            }));
}

// [1-2] 비동기 읽기 (바디)
void ClientSession::ReadBody(std::size_t bodySize)
{
    auto self(shared_from_this());

    boost::asio::async_read(socket_, input_buffer_,
        boost::asio::transfer_exactly(bodySize),
        boost::asio::bind_executor(strand_,
            [this, self, bodySize](boost::system::error_code ec, std::size_t length) {
                if (!ec) {
                    const char* dataPtr = boost::asio::buffer_cast<const char*>(input_buffer_.data());
                    const PacketHeader* header = reinterpret_cast<const PacketHeader*>(dataPtr);
                    const char* payload = dataPtr + sizeof(PacketHeader);

                    // 패킷 처리 위임
                    ProcessPacket(header, payload);

                    input_buffer_.consume(sizeof(PacketHeader) + bodySize);
                    ReadHeader();
                }
                else {
                    Disconnect();
                }
            }));
}

void ClientSession::ProcessPacket(const PacketHeader* header, const char* payload)
{
    uint16_t bodySize = header->size - sizeof(PacketHeader);
    PacketHandler::HandlePacket(shared_from_this(), header->id, payload, bodySize);
}

// [3] 패킷 전송
void ClientSession::Send(uint16_t id, const google::protobuf::Message& msg)
{
    int bodySize = msg.ByteSizeLong();
    int size = sizeof(PacketHeader) + bodySize;

    std::vector<char> sendBuffer(size);

    PacketHeader* header = reinterpret_cast<PacketHeader*>(sendBuffer.data());
    header->size = static_cast<uint16_t>(size);
    header->id = id;

    msg.SerializeToArray(sendBuffer.data() + sizeof(PacketHeader), bodySize);

    EnqueuePacket(sendBuffer);
}

void ClientSession::EnqueuePacket(const std::vector<char>& packet)
{
    auto self(shared_from_this());
    boost::asio::post(strand_, [this, self, packet]() {
        bool write_in_progress = !send_queue_.empty();
        send_queue_.push_back(packet);
        if (!write_in_progress) DoWrite();
    });
}

void ClientSession::DoWrite()
{
    auto self(shared_from_this());
    boost::asio::async_write(socket_,
        boost::asio::buffer(send_queue_.front()),
        boost::asio::bind_executor(strand_,
            [this, self](boost::system::error_code ec, std::size_t) {
                if (!ec) {
                    send_queue_.pop_front();
                    if (!send_queue_.empty()) DoWrite();
                }
                else {
                    Disconnect();
                }
            }));
}