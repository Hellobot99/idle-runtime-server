#pragma once
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "../../Gen/Protocol.pb.h"
#include "Room.h"

class RoomManager {
   public:
    RoomManager() : nextRoomId_(1) {}

    void Initialize();

    int32_t CreateRoom(const std::string& title, const std::string& password = "", int32_t max_user_count = 20);
    std::shared_ptr<Room> GetRoom(int32_t roomId);
    Protocol::S_RoomList GetRoomListPacket();
    bool DeleteRoom(int32_t roomId);

   private:
    void CreateRoomInternal(int32_t roomId, const std::string& title);

   private:
    std::mutex mutex_;
    std::map<int32_t, std::shared_ptr<Room>> rooms_;
    std::atomic<int32_t> nextRoomId_;
};
