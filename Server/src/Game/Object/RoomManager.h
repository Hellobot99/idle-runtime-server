#pragma once
#include <map>
#include <mutex>
#include <memory>
#include "Room.h"

class RoomManager
{
public:
    // 초기화 시 기본 로비(1번 방) 생성 등
    void Initialize() {
        CreateRoom(1); // 1번 방(로비) 생성
    }

    std::shared_ptr<Room> CreateRoom(int32_t roomId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto room = std::make_shared<Room>(roomId);
        rooms_[roomId] = room;
        return room;
    }

    std::shared_ptr<Room> GetRoom(int32_t roomId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = rooms_.find(roomId);
        if (it != rooms_.end()) {
            return it->second;
        }
        return nullptr;
    }
    
private:
    std::mutex mutex_;
    std::map<int32_t, std::shared_ptr<Room>> rooms_;
};