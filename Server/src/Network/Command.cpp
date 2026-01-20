#include "Command.h"
#include "Server.h"
#include "../Game/GameLogic.h"
#include "../Persistence/PersistenceManager.h"
#include "../Game/Object/UserManager.h"
#include "../Game/Object/RoomManager.h"
#include "../Gen/Protocol.pb.h"
#include <iostream>

extern Server* g_Server;

void LogoutCommand::Execute(GameLogic& logic)
{
    std::cout << "[Command] Logout: " << username_ << std::endl;
    // logic.GetUserManager()->RemoveUser(sessionId_);
}

void ChatCommand::Execute(GameLogic& logic)
{
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    // 1. 내가 속한 방 ID 가져오기 (기본값 1번 방으로 가정)
    int32_t myRoomId = session->GetRoomId();
    if (myRoomId == 0) myRoomId = 1; // 임시: 방 없으면 1번 방 취급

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
    // logic.GetRoomManager()->EnterRoom(sessionId_, roomId_);
}

void LeaveRoomCommand::Execute(GameLogic& logic) {
    // logic.GetRoomManager()->LeaveRoom(sessionId_);
}

void MoveCommand::Execute(GameLogic& logic) {
    // logic.GetRoomManager()->HandleMove(sessionId_, vx_, vy_);
}

void CreateRoomCommand::Execute(GameLogic& logic) {
    // logic.GetRoomManager()->CreateRoom(sessionId_, title_);
}

void RoomListCommand::Execute(GameLogic& logic) {
    // logic.GetRoomManager()->SendRoomList(sessionId_);
}

void UpgradeCommand::Execute(GameLogic& logic) {
    // 예: CPU 업그레이드
    // logic.GetGrowthSystem()->TryUpgradeCPU(sessionId_);
    
    // DB 저장 (Write-Back)
    PersistenceManager::Instance().SaveHardwareGrowth(1, 2, 0); // 테스트용 (id:1, cpu:2)
    std::cout << "[Upgrade] Hardware upgrade requested." << std::endl;
}

