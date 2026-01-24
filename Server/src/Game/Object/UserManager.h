#pragma once
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "../../Network/ClientSession.h"
#include "User.h"

class UserManager {
   public:
    void AddUser(std::shared_ptr<User> user);
    void RemoveUser(uint64_t playerId);
    void Broadcast(uint16_t id, const google::protobuf::Message& msg);

    std::shared_ptr<User> FindUser(uint64_t playerId);
    std::shared_ptr<User> FindUserByNickname(const std::string& nickname);

    // 현재 접속자 수
    int GetUserCount() {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<int>(users_.size());
    }

   private:
    std::mutex mutex_;

    // 메인 저장소: PlayerID -> Session
    std::map<uint64_t, std::shared_ptr<User>> users_;

    // 보조 인덱스: Nickname -> PlayerID (빠른 검색용)
    std::map<std::string, uint64_t> nicknameMap_;
};