#include "Room.h"

#include <iostream>

bool Room::Enter(std::shared_ptr<ClientSession> session, const std::string& password) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (maxCount_ <= currentCount_) {
        return false;
    }

    if (!CheckPassword(password)) {
        return false;
    }

    currentCount_++;

    // 1. [중요] 기존 유저들에게 "새로운 사람이 들어왔어요!" 알림
    //    (아직 sessions_에 넣기 전이라서 루프를 돌며 보냅니다)
    Protocol::S_SpawnUser newFacePkt;
    newFacePkt.set_player_uid(session->GetPlayerId());
    newFacePkt.set_nickname(session->GetNickname());
    newFacePkt.set_room_id(roomId_);

    Protocol::S_Chat welcomeMsg;
    welcomeMsg.set_player_uid(0);  // 0 = System Message
    welcomeMsg.set_nickname("SYSTEM");
    welcomeMsg.set_message("[" + session->GetNickname() + "] 님이 입장하셨습니다.");
    welcomeMsg.set_type(Protocol::ChatType::CHAT_TYPE_SYSTEM);

    for (auto& pair : sessions_) {
        auto existingSession = pair.second;
        if (existingSession && existingSession->Socket().is_open()) {
            // 기존 유저에게 신규 유저 정보 전송
            existingSession->Send(Protocol::PacketId::S_SPAWN_USER, newFacePkt);
            existingSession->Send(Protocol::PacketId::S_CHAT, welcomeMsg);

            // 2. [중요] 들어온 사람에게 "기존에 누가 있어요!" 알림 (스냅샷)
            Protocol::S_SpawnUser existingUserPkt;
            existingUserPkt.set_player_uid(existingSession->GetPlayerId());
            existingUserPkt.set_nickname(existingSession->GetNickname());
            existingUserPkt.set_room_id(roomId_);

            session->Send(Protocol::PacketId::S_SPAWN_USER, existingUserPkt);
        }
    }

    // 3. 이제 명단에 추가
    sessions_[session->GetSessionId()] = session;

    return true;
}

void Room::Leave(uint32_t sessionId) {
    std::lock_guard<std::mutex> lock(mutex_);

    // 1. 나가려는 세션 찾기 (정보 확보용)
    auto it = sessions_.find(sessionId);
    if (it == sessions_.end()) return;

    auto leavingSession = it->second;
    uint64_t playerId = leavingSession->GetPlayerId();
    std::string nickname = leavingSession->GetNickname();

    // 2. 명단에서 제거
    sessions_.erase(it);

    // 3. 남은 사람들에게 "누가 나갔어요" 알림
    Protocol::S_DespawnUser byePkt;
    byePkt.set_player_uid(playerId);

    Protocol::S_Chat byeMsg;
    byeMsg.set_player_uid(0);
    byeMsg.set_nickname("SYSTEM");
    byeMsg.set_message("[" + nickname + "] 님이 퇴장하셨습니다.");
    byeMsg.set_type(Protocol::ChatType::CHAT_TYPE_SYSTEM);

    for (auto& pair : sessions_) {
        auto session = pair.second;
        if (session && session->Socket().is_open()) {
            session->Send(Protocol::PacketId::S_DESPAWN_USER, byePkt);
            session->Send(Protocol::PacketId::S_CHAT, byeMsg);
        }
    }
}