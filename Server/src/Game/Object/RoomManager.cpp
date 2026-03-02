#include "RoomManager.h"

void RoomManager::Initialize() {
    CreateRoomInternal(1, "Lobby (Default)");
    nextRoomId_ = 2;
}

int32_t RoomManager::CreateRoom(const std::string& title, const std::string& password, int32_t max_user_count) {
    std::lock_guard<std::mutex> lock(mutex_);

    int32_t newId = nextRoomId_++;
    bool is_private = !password.empty();

    auto room = std::make_shared<Room>(newId, title, password, 0, max_user_count, is_private);
    rooms_[newId] = room;

    return newId;
}

std::shared_ptr<Room> RoomManager::GetRoom(int32_t roomId) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = rooms_.find(roomId);
    if (it != rooms_.end()) {
        return it->second;
    }
    return nullptr;
}

Protocol::S_RoomList RoomManager::GetRoomListPacket() {
    std::lock_guard<std::mutex> lock(mutex_);

    Protocol::S_RoomList pkt;
    for (auto& pair : rooms_) {
        auto room = pair.second;

        auto* info = pkt.add_rooms();
        info->set_room_id(room->GetRoomId());
        info->set_title(room->GetTitle());
        info->set_current_count(room->GetUserCount());
        info->set_max_count(room->GetMaxCount());
        info->set_is_private(room->IsPrivate());
    }
    return pkt;
}

bool RoomManager::DeleteRoom(int32_t roomId) {
    std::lock_guard<std::mutex> lock(mutex_);
    return rooms_.erase(roomId);
}

void RoomManager::CreateRoomInternal(int32_t roomId, const std::string& title) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto room = std::make_shared<Room>(roomId, title, "", 0, 100, false);
    rooms_[roomId] = room;
}
