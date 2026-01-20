#include "PacketHandler.h"
#include "../Persistence/PersistenceManager.h"
#include "../Game/Object/UserManager.h"
#include "../Game/GameLogic.h"
#include "../Network/Server.h"
#include <iostream>

extern Server* g_Server;

// 1. 패킷 분배기 (Switch-Case)
void PacketHandler::HandlePacket(std::shared_ptr<ClientSession> session, uint16_t packetId, const char* buffer, uint16_t len) {
    switch (packetId) {
        case Protocol::PacketId::C_LOGIN: {
            Protocol::C_Login pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleLoginReq(session, pkt);
            break;
        }
        case Protocol::PacketId::C_REGISTER: { // [신규] 회원가입
            Protocol::C_Register pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleRegisterReq(session, pkt);
            break;
        }
        case Protocol::PacketId::C_ENTER_GAME: { // [신규] 게임 데이터 로딩
            Protocol::C_EnterGame pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleEnterGameReq(session, pkt);
            break;
        }
        case Protocol::PacketId::C_CHAT: {
            Protocol::C_Chat pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleChatReq(session, pkt);
            break;
        }
        default:
            std::cout << "Unknown Packet ID: " << packetId << std::endl;
            break;
    }
}

// 2. 로그인 요청 처리 (이제 확인만 합니다)
void PacketHandler::HandleLoginReq(std::shared_ptr<ClientSession> session, const Protocol::C_Login& pkt) {
    std::string authType = pkt.auth_type();
    std::string authKey = pkt.auth_key();
    
    std::cout << "[PacketHandler] 로그인 시도: " << authType << " / " << authKey << std::endl;

    PersistenceManager::Instance().TryLogin(authType, authKey, [session](int64_t userId, std::string nickname) {
        Protocol::S_Login res;
        
        if (userId != -1) {
            // 성공: 세션에 정보 저장
            session->SetPlayerId(userId); // ClientSession에 이 함수 추가 필요
            session->SetNickname(nickname);

            res.set_success(true);
            res.set_player_uid(userId);
            res.set_message("Login Success");
            std::cout << "로그인 성공! ID: " << userId << std::endl;
        } else {
            res.set_success(false);
            res.set_player_uid(0);
            res.set_message("Account not found. Please Register."); 
            std::cout << "로그인 실패 (계정 없음)" << std::endl;
        }

        session->Send(Protocol::PacketId::S_LOGIN, res);
    });
}

// 3. 회원가입 요청 처리 (신규)
void PacketHandler::HandleRegisterReq(std::shared_ptr<ClientSession> session, const Protocol::C_Register& pkt) {
    std::string authType = pkt.auth_type();
    std::string authKey = pkt.auth_key();
    std::string nickname = pkt.nickname();

    std::cout << "[PacketHandler] 회원가입 요청: " << nickname << std::endl;

    PersistenceManager::Instance().RegisterUser(authType, authKey, nickname, [session](int64_t newId) {
        Protocol::S_Register res;
        
        if (newId != -1) {
            res.set_success(true);
            res.set_message("Registration Complete");
            std::cout << "회원가입 완료! New ID: " << newId << std::endl;
        } else {
            res.set_success(false);
            res.set_message("Registration Failed (Duplicate?)");
        }

        session->Send(Protocol::PacketId::S_REGISTER, res);
    });
}

// 4. 게임 진입 요청 (데이터 로딩)
void PacketHandler::HandleEnterGameReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterGame& pkt) {
    // TODO: PersistenceManager에서 LoadFullPlayerData 호출
    // 로드 완료 후 S_PLAYER_INFO 전송
}

// 5. 채팅 요청 처리
void PacketHandler::HandleChatReq(std::shared_ptr<ClientSession> session, const Protocol::C_Chat& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<ChatCommand>(
        session->GetSessionId(), 
        pkt.message()
    );

    if (g_Server) {
        g_Server->GetGLTInputQueue().Push(std::move(cmd));
    }
}