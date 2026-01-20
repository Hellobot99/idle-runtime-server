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

    if (session == nullptr) {
        return; 
    }

    uint64_t playerId = session->GetPlayerId();
    std::string nickname = session->GetNickname();

    // 방 ID는 1로 고정 (나중에 RoomManager 생기면 logic.GetRoomManager()... 로 변경)
    PersistenceManager::Instance().SaveChat(1, playerId, nickname, message_);

    // 5. 브로드캐스팅 패킷 조립
    Protocol::S_Chat res;
    res.set_player_uid(playerId);
    res.set_nickname(nickname);
    res.set_message(message_);
    res.set_channel_id(1);

    // 6. 전송
    g_Server->Broadcast(Protocol::PacketId::S_CHAT, res);

    std::cout << "📢 [Chat] " << nickname << ": " << message_ << std::endl;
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

