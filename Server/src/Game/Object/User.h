#pragma once
#include <memory>
#include <string>

#include "../../Gen/Protocol.pb.h"
#include "../../Network/ClientSession.h"

class User : public std::enable_shared_from_this<User> {
   public:
    User(uint64_t playerId, std::string nickname, std::shared_ptr<ClientSession> session)
        : playerId_(playerId), nickname_(nickname), session_(session) {}

    ~User() = default;

    uint64_t GetPlayerId() const {
        return playerId_;
    }
    std::string GetNickname() const {
        return nickname_;
    }

    void Send(uint16_t id, const google::protobuf::Message& msg) {
        if (auto session = session_.lock()) {
            session->Send(id, msg);
        }
    }

    void Disconnect() {
        if (auto session = session_.lock()) {
            session->Disconnect();
        }
    }

    void SetInfo(int32_t hp, int32_t mp) {
        hp_ = hp;
        mp_ = mp;
    }

    void SetRoomId(int32_t roomId) {
        roomId_ = roomId;
    }

    int32_t GetRoomId() const {
        return roomId_;
    }

    void SetCrewId(int32_t id) {
        crewId_ = id;
    }

    int32_t GetCrewId() const {
        return crewId_;
    }

   public:
    int32_t hp_ = 100;
    int32_t mp_ = 50;

   private:
    uint64_t playerId_;
    std::string nickname_;
    int32_t roomId_ = 0;
    int32_t crewId_ = 0;

    std::weak_ptr<ClientSession> session_;
};