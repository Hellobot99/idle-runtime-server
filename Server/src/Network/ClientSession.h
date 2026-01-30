#pragma once

#include <boost/asio.hpp>
#include <deque>
#include <memory>
#include <vector>

#include "../Gen/Protocol.pb.h"
#include "PacketHeader.h"

using boost::asio::ip::tcp;

class ClientSession : public std::enable_shared_from_this<ClientSession> {
   public:
    ClientSession(boost::asio::io_context& io_context, uint32_t sessionId);
    ~ClientSession();

    void Start();
    void Disconnect();

    void Send(uint16_t id, const google::protobuf::Message& msg);

    tcp::socket& Socket() {
        return socket_;
    }
    uint32_t GetSessionId() const {
        return sessionId_;
    }

    // [수정/추가] 닉네임 관련 (PacketHandler에서 GetNickname() 호출 시 사용)
    void SetNickname(const std::string& name) {
        name_ = name;
    }
    std::string GetNickname() const {
        return name_;
    }

    // [신규] 플레이어 고유 ID (DB PK) - 로그인 여부 확인용
    void SetPlayerId(uint64_t id) {
        playerId_ = id;
    }
    uint64_t GetPlayerId() const {
        return playerId_;
    }

    // (하위 호환성을 위해 남겨둠, 필요 없으면 삭제 가능)
    void SetName(const std::string& name) {
        name_ = name;
    }
    std::string GetName() const {
        return name_;
    }

    void SetRoomId(int32_t roomId) {
        roomId_ = roomId;
    }
    int32_t GetRoomId() const {
        return roomId_;
    }

   private:
    void ReadHeader();
    void ReadBody(std::size_t bodySize);

    // 이 함수 구현부는 PacketHandler::HandlePacket(...)을 호출하도록 cpp에서 수정하셨죠?
    void ProcessPacket(const PacketHeader* header, const char* payload);

    void EnqueuePacket(const std::vector<char>& packet);
    void DoWrite();

   private:
    tcp::socket socket_;
    boost::asio::strand<boost::asio::io_context::executor_type> strand_;

    uint32_t sessionId_;

    uint64_t playerId_ = 0;

    std::string name_;  // 닉네임 저장용
    int32_t roomId_ = 0;

    boost::asio::streambuf input_buffer_;
    std::deque<std::vector<char>> send_queue_;
};