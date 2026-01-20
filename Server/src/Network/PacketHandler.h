#pragma once
#include <memory>

#include "../Gen/Protocol.pb.h"
#include "../Network/ClientSession.h"

class PacketHandler {
   public:
    // 메인 진입점
    static void HandlePacket(std::shared_ptr<ClientSession> session, uint16_t packetId, const char* buffer,
                             uint16_t len);

    // [1] 인증 관련 (비동기 DB 처리)
    static void HandleLoginReq(std::shared_ptr<ClientSession> session, const Protocol::C_Login& pkt);
    static void HandleRegisterReq(std::shared_ptr<ClientSession> session, const Protocol::C_Register& pkt);

    // [2] 게임 진입
    static void HandleEnterGameReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterGame& pkt);

    // [3] 인게임 로직 (Command 생성 -> Queue)
    static void HandleChatReq(std::shared_ptr<ClientSession> session, const Protocol::C_Chat& pkt);

    // [4] 룸 관리 로직 (Command 생성 -> Queue)
    static void HandleCreateRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_CreateRoom& pkt);
    static void HandleRoomListReq(std::shared_ptr<ClientSession> session, const Protocol::C_RoomList& pkt);
    static void HandleEnterRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterRoom& pkt);
    static void HandleLeaveRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_LeaveRoom& pkt);
};