#pragma once
#include <map>
#include <memory>
#include <mutex>

#include "../../Gen/Protocol.pb.h"
#include "../../Network/ClientSession.h"

class Room {
   public:
    Room(int32_t roomId, const std::string& title, const std::string& password = "")
        : roomId_(roomId), title_(title), password_(password) {}
    ~Room() = default;

    int32_t GetRoomId() const {
        return roomId_;
    }

    std::string GetTitle() const {
        return title_;
    }

    bool HasPassword() const {
        return !password_.empty();
    }

    bool CheckPassword(const std::string& password) const {
        return password_ == password;
    }
    int32_t GetUserCount() {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<int32_t>(sessions_.size());
    }

    // 방 입장
    void Enter(std::shared_ptr<ClientSession> session);

    // 방 퇴장
    void Leave(uint32_t sessionId);

    // 방 내부 브로드캐스트
    void Broadcast(uint16_t id, const google::protobuf::Message& msg) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& pair : sessions_) {
            auto session = pair.second;
            if (session && session->Socket().is_open()) {
                session->Send(id, msg);
            }
        }
    }

   private:
    int32_t roomId_;
    std::string title_;
    std::string password_;
    std::mutex mutex_;
    std::map<uint32_t, std::shared_ptr<ClientSession>> sessions_;
};