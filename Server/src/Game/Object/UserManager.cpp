#include "UserManager.h"

#include <iostream>

void UserManager::AddUser(std::shared_ptr<User> user) {
    std::lock_guard<std::mutex> lock(mutex_);

    uint64_t playerId = user->GetPlayerId();

    auto it = users_.find(playerId);
    if (it != users_.end()) {
        std::cerr << "[UserManager] ⚠️ 경고: 로직 오류로 중복 유저가 진입했습니다. 덮어씁니다: " << playerId
                  << std::endl;
        nicknameMap_.erase(it->second->GetNickname());
        users_.erase(it);
    }

    // 유저 등록
    users_[playerId] = user;
    nicknameMap_[user->GetNickname()] = playerId;
}

void UserManager::RemoveUser(uint64_t playerId) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = users_.find(playerId);
    if (it != users_.end()) {
        std::string nickname = it->second->GetNickname();
        nicknameMap_.erase(nickname);

        users_.erase(it);
    }
}

void UserManager::Broadcast(uint16_t id, const google::protobuf::Message& msg) {
    std::lock_guard<std::mutex> lock(mutex_);

    for (auto& [playerId, user] : users_) {
        if (user) {
            user->Send(id, msg);
        }
    }
}

std::shared_ptr<User> UserManager::FindUser(uint64_t playerId) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = users_.find(playerId);
    if (it != users_.end()) return it->second;
    return nullptr;
}

void UserManager::UpdateNickname(uint64_t playerId, const std::string& oldNick, const std::string& newNick) {
    std::lock_guard<std::mutex> lock(mutex_);
    nicknameMap_.erase(oldNick);
    nicknameMap_[newNick] = playerId;
}

std::shared_ptr<User> UserManager::FindUserByNickname(const std::string& nickname) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = nicknameMap_.find(nickname);
    if (it == nicknameMap_.end()) return nullptr;

    uint64_t playerId = it->second;
    auto userIt = users_.find(playerId);
    if (userIt != users_.end()) return userIt->second;

    return nullptr;
}