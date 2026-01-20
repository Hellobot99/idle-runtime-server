#include "Command.h"
#include "Server.h"
#include "../Game/GameLogic.h"
#include "../Persistence/PersistenceManager.h"
#include "../Game/Object/UserManager.h"
#include "../Game/Object/RoomManager.h"
#include "../Gen/Protocol.pb.h"
#include <iostream>

extern Server* g_Server;

void RegisterCommand::Execute(GameLogic& logic)
{
    // 1. DB 처리 (비동기 결과 대기는 복잡하므로 여기선 동기식 예시 혹은 로직만 수행)
    std::cout << "[Command] Register Request: " << username_ << std::endl;
    
    // PersistenceManager::Instance().RegisterUser(username_, password_, ...);
}

void LoginCommand::Execute(GameLogic& logic)
{
    // 1. DB 인증 시도
    int dbId = 1; // 테스트용 임시 성공 처리
    // int dbId = PersistenceManager::Instance().AuthenticateUser(username_, password_);

    if (dbId > 0)
    {
        // 2. 메모리에 유저 등록
        auto session = g_Server->GetSession(sessionId_);
        if (session) {
            // ClientSession.h에 SetAuthorized가 없다면 주석 유지 또는 삭제
            // session->SetAuthorized(true); 
            session->SetName(username_);
            
            // [수정 포인트 1] S_LOGIN(상수)이 아니라 S_Login(클래스)이어야 함
            Protocol::S_Login res; 
            res.set_success(true);
            res.set_player_uid(dbId);
            res.set_message("Welcome Hacker!");
            
            // [수정 포인트 2] 패킷 ID는 Enum 상수(Protocol::S_LOGIN)를 사용
            session->Send(Protocol::S_LOGIN, res); 

            std::cout << "[Login] Success: " << username_ << " (DB_ID: " << dbId << ")" << std::endl;
            
            // 유저 매니저에 등록 (옵션)
            // logic.GetUserManager()->AddUser(sessionId_, username_);
        }
    }
    else
    {
        std::cout << "[Login] Failed: " << username_ << std::endl;
        
        // 실패 패킷 전송 (옵션)
        auto session = g_Server->GetSession(sessionId_);
        if (session) {
            Protocol::S_Login res;
            res.set_success(false);
            res.set_message("Invalid User or Password");
            session->Send(Protocol::S_LOGIN, res);
        }
    }
}

void LogoutCommand::Execute(GameLogic& logic)
{
    std::cout << "[Command] Logout: " << username_ << std::endl;
    // logic.GetUserManager()->RemoveUser(sessionId_);
}

void ChatCommand::Execute(GameLogic& logic)
{
    // 1. 콘솔 로그로 확인
    std::cout << "📢 [ChatCommand] Executing... Msg: " << message_ << std::endl;

    // 2. DB 저장 요청 (GameLogic 스레드에서 안전하게 호출)
    // 방 ID는 일단 1로 고정, 닉네임은 세션에서 가져오거나 일단 "User"로 고정
    PersistenceManager::Instance().SaveChat(1, sessionId_, "User", message_);

    // 3. (옵션) 같은 방 사람들에게 브로드캐스트
    // logic.GetRoomManager()->BroadcastChat(sessionId_, message_);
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

