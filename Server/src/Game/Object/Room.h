#pragma once
#include <map>
#include <memory>
#include <mutex>

#include "../../Gen/Protocol.pb.h"
#include "../../Network/ClientSession.h"

class Room {
   public:
    Room(int32_t roomId, const std::string& title, const std::string& password = "", int32_t current_count = 0,
         int32_t max_count = 20, bool is_private = false)
        : roomId_(roomId),
          title_(title),
          password_(password),
          currentCount_(current_count),
          maxCount_(max_count),
          isPrivate_(is_private) {}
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

    std::string GetPassword() const {
        return password_;
    }

    int32_t GetCurrentCount() const {
        return currentCount_;
    }

    int32_t GetMaxCount() const {
        return maxCount_;
    }

    bool IsPrivate() const {
        return isPrivate_;
    }

    bool CheckPassword(const std::string& password) const {
        return password_ == password;
    }
    int32_t GetUserCount() {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<int32_t>(sessions_.size());
    }

    // 방 입장
    bool Enter(std::shared_ptr<ClientSession> session, const std::string& password);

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
    int32_t currentCount_;
    int32_t maxCount_;
    bool isPrivate_;
    std::mutex mutex_;
    std::map<uint32_t, std::shared_ptr<ClientSession>> sessions_;
};