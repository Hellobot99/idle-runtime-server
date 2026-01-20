// Server/src/Network/PacketHandler.cpp
#include "PacketHandler.h"
#include "../Persistence/PersistenceManager.h"
#include "../Game/Object/UserManager.h" // 나중에 유저 관리할 때 필요
#include <iostream>

// 1. 패킷 분배기 (Switch-Case)
void PacketHandler::HandlePacket(std::shared_ptr<ClientSession> session, uint16_t packetId, const char* buffer, uint16_t len) {
    switch (packetId) {
        case Protocol::PacketId::C_LOGIN: {
            Protocol::C_Login pkt;
            if (pkt.ParseFromArray(buffer, len)) {
                HandleLoginReq(session, pkt);
            }
            break;
        }
        case Protocol::PacketId::C_CHAT: {
            Protocol::C_Chat pkt;
            if (pkt.ParseFromArray(buffer, len)) {
                HandleChatReq(session, pkt);
            }
            break;
        }
        default:
            std::cout << "Unknown Packet ID: " << packetId << std::endl;
            break;
    }
}

// 2. 로그인 요청 처리
void PacketHandler::HandleLoginReq(std::shared_ptr<ClientSession> session, const Protocol::C_Login& pkt) {
    std::string deviceId = pkt.user_id();
    
    std::cout << "[PacketHandler] 로그인 요청 받음: " << deviceId << std::endl;

    // 아까 만든 PersistenceManager 호출! (비동기)
    PersistenceManager::Instance().TryLogin("DEVICE", deviceId, [session, deviceId](int64_t userId) {
        if (userId == -1) {
            // 유저 없음 -> 회원가입 시도
            std::string newNick = "Guest_" + deviceId.substr(0, 4);
            PersistenceManager::Instance().RegisterUser("DEVICE", deviceId, newNick, [session](int64_t newId) {
                // 회원가입 완료 후 응답 패킷 전송
                Protocol::S_Login res;
                res.set_success(true);
                res.set_player_uid(newId);
                
                // TODO: 세션에 로그인 정보 저장 (session->SetPlayerId(newId))
                // session->Send(res); // 전송 (Send 함수는 ClientSession에 구현 필요)
                std::cout << "회원가입 및 로그인 성공! ID: " << newId << std::endl;
            });
        } else {
            // 로그인 성공
            Protocol::S_Login res;
            res.set_success(true);
            res.set_player_uid(userId);
            
            // session->Send(res);
            std::cout << "로그인 성공! ID: " << userId << std::endl;
        }
    });
}

// 3. 채팅 요청 처리
void PacketHandler::HandleChatReq(std::shared_ptr<ClientSession> session, const Protocol::C_Chat& pkt) {
    // TODO: 로그인 여부 체크
    // if (!session->IsLoggedIn()) return;

    std::cout << "[Chat] " << pkt.nickname() << ": " << pkt.message() << std::endl;

    // TODO: BroadCast 로직 (접속한 모든 사람에게 뿌리기)
}