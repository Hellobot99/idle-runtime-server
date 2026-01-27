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

    uint64_t GetCredits() const {
        return credits_;
    }
    void SetCredits(uint64_t credits) {
        credits_ = credits;
    }

    bool SpendCredits(uint64_t amount) {
        if (credits_ < amount) return false;
        credits_ -= amount;
        return true;
    }

    int32_t GetCpuLevel() const {
        return cpuLevel_;
    }
    void SetCpuLevel(int32_t level) {
        cpuLevel_ = level;
    }

    int32_t GetRamLevel() const {
        return ramLevel_;
    }
    void SetRamLevel(int32_t level) {
        ramLevel_ = level;
    }

    int32_t GetNetworkLevel() const {
        return networkLevel_;
    }
    void SetNetworkLevel(int32_t level) {
        networkLevel_ = level;
    }

   private:
    uint64_t playerId_;
    std::string nickname_;
    uint64_t credits_ = 1000;
    int32_t cpuLevel_ = 1;
    int32_t ramLevel_ = 1;
    int32_t networkLevel_ = 1;

    int32_t roomId_ = 0;
    int32_t crewId_ = 0;

    std::weak_ptr<ClientSession> session_;
};