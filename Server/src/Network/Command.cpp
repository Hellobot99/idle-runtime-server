#include "Command.h"

#include <iostream>

#include "../Game/GameLogic.h"
#include "../Game/Object/RoomManager.h"
#include "../Game/Object/UserManager.h"
#include "../Gen/Protocol.pb.h"
#include "../Persistence/PersistenceManager.h"
#include "Server.h"

extern Server* g_Server;

void LogoutCommand::Execute(GameLogic& logic) {
    std::cout << "[Command] Logout: " << username_ << std::endl;
    // logic.GetUserManager()->RemoveUser(sessionId_);
}

void ChatCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    // 1. 내가 속한 방 ID 가져오기 (기본값 1번 방으로 가정)
    int32_t myRoomId = session->GetRoomId();
    if (myRoomId == 0) myRoomId = 1;  // 임시: 방 없으면 1번 방 취급

    // 2. 패킷 조립
    Protocol::S_Chat res;
    res.set_player_uid(session->GetPlayerId());
    res.set_nickname(session->GetNickname());
    res.set_message(message_);
    res.set_channel_id(myRoomId);

    // 3. [변경] Server 전체 브로드캐스트가 아니라, Room 브로드캐스트 사용
    auto room = logic.GetRoomManager()->GetRoom(myRoomId);
    if (room) {
        room->Broadcast(Protocol::PacketId::S_CHAT, res);
        std::cout << "[Chat] Room " << myRoomId << " - " << message_ << std::endl;
    } else {
        std::cout << "[Chat] Room not found: " << myRoomId << std::endl;
    }

    // 4. DB 저장
    PersistenceManager::Instance().SaveChat(myRoomId, session->GetPlayerId(), session->GetNickname(), message_);
}

void EnterRoomCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    int32_t currentRoomId = session->GetRoomId();
    int32_t targetRoomId = roomId_;

    // 1. 이미 같은 방이면 무시 or 실패 처리
    if (currentRoomId == targetRoomId) {
        // 실패 패킷 전송 로직...
        return;
    }

    // 2. 기존 방이 있다면 먼저 퇴장 처리 (자동 이동)
    if (currentRoomId != 0) {
        auto oldRoom = logic.GetRoomManager()->GetRoom(currentRoomId);
        if (oldRoom) oldRoom->Leave(sessionId_);
    }

    // 3. 새 방 찾기
    auto newRoom = logic.GetRoomManager()->GetRoom(targetRoomId);
    if (newRoom) {
        // 성공: 방에 넣고 세션 정보 갱신
        newRoom->Enter(session);
        session->SetRoomId(targetRoomId);

        // 응답 전송
        Protocol::S_EnterRoom res;
        res.set_success(true);
        res.set_room_id(targetRoomId);
        session->Send(Protocol::PacketId::S_ENTER_ROOM, res);

        std::cout << "[Room] User " << session->GetNickname() << " entered Room " << targetRoomId << std::endl;
    } else {
        // 실패: 방이 없음
        Protocol::S_EnterRoom res;
        res.set_success(false);
        session->Send(Protocol::PacketId::S_ENTER_ROOM, res);
    }
}

// [방 퇴장]
void LeaveRoomCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    int32_t currentRoomId = session->GetRoomId();

    if (currentRoomId == 0) {
        // 이미 나간 상태 (로비)
        return;
    }

    auto room = logic.GetRoomManager()->GetRoom(currentRoomId);
    if (room) {
        room->Leave(sessionId_);
    }

    // 세션 정보 초기화 (0 = 로비/대기 상태)
    session->SetRoomId(0);

    // 응답 전송
    Protocol::S_LeaveRoom res;
    res.set_success(true);
    res.set_prev_room_id(currentRoomId);
    session->Send(Protocol::PacketId::S_LEAVE_ROOM, res);

    std::cout << "[Room] User " << session->GetNickname() << " left Room " << currentRoomId << std::endl;
}

// [방 생성]
void CreateRoomCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    // 1. 방 만들기 (RoomManager에게 요청)
    int32_t newRoomId = logic.GetRoomManager()->CreateRoom(title_);

    // 2. 결과 전송
    Protocol::S_CreateRoom res;
    res.set_success(true);
    res.set_room_id(newRoomId);
    res.set_title(title_);
    session->Send(Protocol::PacketId::S_CREATE_ROOM, res);

    std::cout << "[Room] Created: " << title_ << " (ID: " << newRoomId << ")" << std::endl;

    // 3. (옵션) 만든 방으로 바로 입장 시키기
    //    클라가 S_CREATE_ROOM 받고 C_ENTER_ROOM을 보내게 해도 되고,
    //    여기서 강제로 Enter logic을 태워도 됩니다.
    //    (깔끔하게 하려면 클라가 응답 받고 입장 요청 보내는 게 좋음)
}

// [방 목록 조회]
void RoomListCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    // 1. 룸 매니저에서 목록 패킷 받아오기
    Protocol::S_RoomList res = logic.GetRoomManager()->GetRoomListPacket();

    // 2. 전송
    session->Send(Protocol::PacketId::S_ROOM_LIST, res);

    std::cout << "[Room] Sent RoomList to " << session->GetNickname() << std::endl;
}

void UpgradeCommand::Execute(GameLogic& logic) {
    // 예: CPU 업그레이드
    // logic.GetGrowthSystem()->TryUpgradeCPU(sessionId_);

    // DB 저장 (Write-Back)
    PersistenceManager::Instance().SaveHardwareGrowth(1, 2, 0);  // 테스트용 (id:1, cpu:2)
    std::cout << "[Upgrade] Hardware upgrade requested." << std::endl;
}
