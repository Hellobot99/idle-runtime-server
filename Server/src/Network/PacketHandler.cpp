#include "PacketHandler.h"

#include <iostream>

#include "../Game/GameLogic.h"
#include "../Network/Command.h"
#include "../Network/Server.h"
#include "../Persistence/PersistenceManager.h"

extern Server* g_Server;

// =============================================================
// 1. 패킷 분배기 (Switch-Case)
// =============================================================
void PacketHandler::HandlePacket(std::shared_ptr<ClientSession> session, uint16_t packetId, const char* buffer,
                                 uint16_t len) {
    switch (packetId) {
        // --- 인증 ---
        case Protocol::PacketId::C_LOGIN: {
            Protocol::C_Login pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleLoginReq(session, pkt);
            break;
        }
        case Protocol::PacketId::C_REGISTER: {
            Protocol::C_Register pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleRegisterReq(session, pkt);
            break;
        }

        // --- 게임 진입 ---
        case Protocol::PacketId::C_ENTER_GAME: {
            Protocol::C_EnterGame pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleEnterGameReq(session, pkt);
            break;
        }

        // --- 채팅 ---
        case Protocol::PacketId::C_CHAT: {
            Protocol::C_Chat pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleChatReq(session, pkt);
            break;
        }

        // --- 룸 관리 (신규 추가) ---
        case Protocol::PacketId::C_CREATE_ROOM: {
            Protocol::C_CreateRoom pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleCreateRoomReq(session, pkt);
            break;
        }
        case Protocol::PacketId::C_ROOM_LIST: {
            Protocol::C_RoomList pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleRoomListReq(session, pkt);
            break;
        }
        case Protocol::PacketId::C_ENTER_ROOM: {
            Protocol::C_EnterRoom pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleEnterRoomReq(session, pkt);
            break;
        }
        case Protocol::PacketId::C_LEAVE_ROOM: {
            Protocol::C_LeaveRoom pkt;
            if (pkt.ParseFromArray(buffer, len)) HandleLeaveRoomReq(session, pkt);
            break;
        }

        default:
            std::cout << "Unknown Packet ID: " << packetId << std::endl;
            break;
    }
}

// =============================================================
// 2. 인증 관련 처리 (비동기 DB)
// =============================================================

void PacketHandler::HandleLoginReq(std::shared_ptr<ClientSession> session, const Protocol::C_Login& pkt) {
    std::string authType = pkt.auth_type();
    std::string authKey = pkt.auth_key();

    std::cout << "[PacketHandler] 로그인 시도: " << authType << " / " << authKey << std::endl;

    PersistenceManager::Instance().TryLogin(authType, authKey, [session](int64_t userId, std::string nickname) {
        Protocol::S_Login res;
        if (userId != -1) {
            session->SetPlayerId(userId);
            session->SetNickname(nickname);  // 세션에 닉네임 저장
            res.set_success(true);
            res.set_player_uid(userId);
            res.set_message("Login Success");
            std::cout << "로그인 성공! ID: " << userId << " Nick: " << nickname << std::endl;
        } else {
            res.set_success(false);
            res.set_player_uid(0);
            res.set_message("Account not found. Please Register.");
            std::cout << "로그인 실패 (계정 없음)" << std::endl;
        }
        session->Send(Protocol::PacketId::S_LOGIN, res);
    });
}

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

// =============================================================
// 3. 게임 로직 처리 (Command -> Queue)
// =============================================================

void PacketHandler::HandleEnterGameReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterGame& pkt) {
    // TODO: DB에서 유저 데이터 전체 로드 후 S_PLAYER_INFO 전송
}

void PacketHandler::HandleChatReq(std::shared_ptr<ClientSession> session, const Protocol::C_Chat& pkt) {
    if (session->GetPlayerId() == 0) return;  // 로그인 체크

    auto cmd = std::make_unique<ChatCommand>(session->GetSessionId(), pkt.message());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 방 생성
void PacketHandler::HandleCreateRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_CreateRoom& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<CreateRoomCommand>(session->GetSessionId(), pkt.title());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 방 목록 조회
void PacketHandler::HandleRoomListReq(std::shared_ptr<ClientSession> session, const Protocol::C_RoomList& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<RoomListCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 방 입장
void PacketHandler::HandleEnterRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterRoom& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<EnterRoomCommand>(session->GetSessionId(), pkt.room_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 방 퇴장
void PacketHandler::HandleLeaveRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_LeaveRoom& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<LeaveRoomCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}