#pragma once

#include <boost/asio.hpp>
#include <memory>
#include <deque>
#include <vector>
#include "PacketHeader.h"
#include "../Gen/Protocol.pb.h" 

using boost::asio::ip::tcp;

class ClientSession : public std::enable_shared_from_this<ClientSession>
{
public:
    ClientSession(boost::asio::io_context& io_context, uint32_t sessionId);
    ~ClientSession();

    void Start();
    void Disconnect();

    void Send(uint16_t id, const google::protobuf::Message& msg);

    tcp::socket& Socket() { return socket_; }
    uint32_t GetSessionId() const { return sessionId_; }
    void SetName(const std::string& name) { name_ = name; }
    std::string GetName() const { return name_; }

private:
    void ReadHeader();
    void ReadBody(std::size_t bodySize);
    
    void ProcessPacket(const PacketHeader* header, const char* payload);

    void EnqueuePacket(const std::vector<char>& packet);
    void DoWrite();

private:
    tcp::socket socket_;
    boost::asio::strand<boost::asio::io_context::executor_type> strand_;
    
    uint32_t sessionId_;
    std::string name_;

    boost::asio::streambuf input_buffer_;
    std::deque<std::vector<char>> send_queue_;
};