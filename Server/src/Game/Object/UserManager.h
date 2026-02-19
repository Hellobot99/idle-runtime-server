#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#include "../../Network/ClientSession.h"
#include "User.h"

class UserManager {
   public:
    void AddUser(std::shared_ptr<User> user);
    void RemoveUser(uint64_t playerId);
    void Broadcast(uint16_t id, const google::protobuf::Message& msg);

    std::shared_ptr<User> FindUser(uint64_t playerId);
    std::shared_ptr<User> FindUserByNickname(const std::string& nickname);
    void UpdateNickname(uint64_t playerId, const std::string& oldNick, const std::string& newNick);
    std::unordered_map<uint64_t, std::shared_ptr<User>>& GetUsers() {
        return users_;
    }

    // 현재 접속자 수
    int GetUserCount() {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<int>(users_.size());
    }

   private:
    std::mutex mutex_;
    std::unordered_map<uint64_t, std::shared_ptr<User>> users_;
    std::unordered_map<std::string, uint64_t> nicknameMap_;
};