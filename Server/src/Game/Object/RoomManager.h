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
    // 생성자에서 방 번호 시작값 초기화
    RoomManager() : nextRoomId_(1) {}

    // 초기화
    void Initialize() {
        // 1번 방(로비)은 고정으로 생성
        // 주의: Room 클래스 생성자가 (id, title)을 받도록 수정되어 있어야 합니다.
        CreateRoomInternal(1, "Lobby (Default)");
        nextRoomId_ = 2;  // 다음 방은 2번부터
    }

    // [수정] 외부에서 요청 시: 제목만 주면 ID 자동 생성 후 반환
    int32_t CreateRoom(const std::string& title) {
        std::lock_guard<std::mutex> lock(mutex_);

        int32_t newId = nextRoomId_++;
        auto room = std::make_shared<Room>(newId, title);
        rooms_[newId] = room;

        return newId;
    }

    // [기존 유지] 방 찾기
    std::shared_ptr<Room> GetRoom(int32_t roomId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = rooms_.find(roomId);
        if (it != rooms_.end()) {
            return it->second;
        }
        return nullptr;
    }

    // [신규] 방 목록 패킷 생성
    Protocol::S_RoomList GetRoomListPacket() {
        std::lock_guard<std::mutex> lock(mutex_);

        Protocol::S_RoomList pkt;
        for (auto& pair : rooms_) {
            auto room = pair.second;

            // 패킷에 방 정보 추가 (repeated 필드)
            auto* info = pkt.add_rooms();
            info->set_room_id(room->GetRoomId());
            info->set_title(room->GetTitle());              // Room.h에 GetTitle() 있어야 함
            info->set_current_count(room->GetUserCount());  // Room.h에 GetUserCount() 있어야 함
        }
        return pkt;
    }

   private:
    // 내부용: 강제로 특정 번호 방 생성 (로비 생성용)
    void CreateRoomInternal(int32_t roomId, const std::string& title) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto room = std::make_shared<Room>(roomId, title);
        rooms_[roomId] = room;
    }

   private:
    std::mutex mutex_;
    std::map<int32_t, std::shared_ptr<Room>> rooms_;
    std::atomic<int32_t> nextRoomId_;  // 방 번호 자동 증가용
};