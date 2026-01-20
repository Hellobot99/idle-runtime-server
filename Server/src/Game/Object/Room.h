#pragma once
#include <map>
#include <mutex>
#include <memory>
#include "../../Network/ClientSession.h"
#include "../../Gen/Protocol.pb.h"

class Room
{
public:
    Room(int32_t roomId) : roomId_(roomId) {}
    ~Room() = default;

    int32_t GetRoomId() const { return roomId_; }

    // 방 입장
    void Enter(std::shared_ptr<ClientSession> session) {
        std::lock_guard<std::mutex> lock(mutex_);
        sessions_[session->GetSessionId()] = session;
    }

    // 방 퇴장
    void Leave(uint32_t sessionId) {
        std::lock_guard<std::mutex> lock(mutex_);
        sessions_.erase(sessionId);
    }

    // [핵심] 방 내부 브로드캐스트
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
    std::mutex mutex_;
    
    // 이 방에 있는 세션들 관리 (SessionID -> Session)
    std::map<uint32_t, std::shared_ptr<ClientSession>> sessions_;
};