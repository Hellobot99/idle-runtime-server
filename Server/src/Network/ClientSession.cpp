#include "ClientSession.h"
#include "Server.h"
#include "Command.h"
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

    // 로그아웃 처리
    if (!name_.empty()) {
        auto cmd = std::make_unique<LogoutCommand>(sessionId_, name_);
        if (g_Server) Server::GetGLTInputQueue().Push(std::move(cmd));
    }

    boost::system::error_code ec;
    socket_.close(ec);
    std::cout << "[Session] Disconnected Client: " << sessionId_ << std::endl;
}

// -----------------------------------------------------------
// [1] 비동기 읽기 (Boost.Asio)
// -----------------------------------------------------------
void ClientSession::ReadHeader()
{
    auto self(shared_from_this());

    // [수정] PacketHeader 사용 (PacketHeader -> PacketHeader 통일)
    boost::asio::async_read(socket_, input_buffer_,
        boost::asio::transfer_exactly(sizeof(PacketHeader)),
        boost::asio::bind_executor(strand_,
            [this, self](boost::system::error_code ec, std::size_t length) {
                if (!ec) {
                    const PacketHeader* header = boost::asio::buffer_cast<const PacketHeader*>(input_buffer_.data());

                    // 패킷 검증
                    if (header->size < sizeof(PacketHeader) || header->size > 10000) {
                        Disconnect();
                        return;
                    }

                    // 바디 읽기
                    std::size_t bodySize = header->size - sizeof(PacketHeader);
                    if (bodySize > 0) ReadBody(bodySize);
                    else {
                        // 바디 없는 패킷 처리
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

                    // Protobuf 파싱 호출
                    ProcessPacket(header, payload);

                    input_buffer_.consume(sizeof(PacketHeader) + bodySize);
                    ReadHeader();
                }
                else {
                    Disconnect();
                }
            }));
}

// -----------------------------------------------------------
// [2] 패킷 파싱 (Google Protobuf)
// -----------------------------------------------------------
void ClientSession::ProcessPacket(const PacketHeader* header, const char* payload)
{
    std::unique_ptr<ICommand> command = nullptr;
    int bodySize = header->size - sizeof(PacketHeader);

    // [수정] switch문에서 PacketId Enum 사용
    // 주의: Proto 파일에 'enum PacketId { ... }'가 정의되어 있어야 합니다.
    switch (header->id)
    {
    case Protocol::C_LOGIN:
    {
        Protocol::C_Login pkt; 
        if (pkt.ParseFromArray(payload, bodySize))
        {
            // Proto 정의: string user_id = 1;
            std::cout << "[RECV] LOGIN_REQ: " << pkt.user_id() << std::endl;
            
            // LoginCommand 생성
            command = std::make_unique<LoginCommand>(sessionId_, pkt.user_id(), pkt.password());
        }
        break;
    }

    case Protocol::C_CHAT:
    {
        Protocol::C_Chat pkt;
        if (pkt.ParseFromArray(payload, bodySize))
        {
            // [수정] Proto 정의에 맞춰 .msg() -> .message() 로 변경
            std::cout << "[RECV] CHAT: " << pkt.message() << std::endl;
            
            // ChatCommand 생성 (channel_id는 ChatCommand 구조에 따라 추가 전달 필요)
            command = std::make_unique<ChatCommand>(sessionId_, pkt.message());
        }
        break;
    }
    
    // 필요한 경우 다른 케이스 추가 (C_MOVE 등)
    }

    if (command && g_Server) {
        Server::GetGLTInputQueue().Push(std::move(command));
    }
}

// [3] 패킷 전송 (Protobuf Serialization)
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