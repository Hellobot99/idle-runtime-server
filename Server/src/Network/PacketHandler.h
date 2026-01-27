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
    static void HandleWhisperReq(std::shared_ptr<ClientSession> session, const Protocol::C_Whisper& pkt);

    // [4] 룸 관리 로직 (Command 생성 -> Queue)
    static void HandleCreateRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_CreateRoom& pkt);
    static void HandleRoomListReq(std::shared_ptr<ClientSession> session, const Protocol::C_RoomList& pkt);
    static void HandleEnterRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterRoom& pkt);
    static void HandleLeaveRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_LeaveRoom& pkt);

    // [5] 크루(길드) 관련 핸들러
    static void HandleCreateCrewReq(std::shared_ptr<ClientSession> session, const Protocol::C_CreateCrew& pkt);
    static void HandleCrewListReq(std::shared_ptr<ClientSession> session, const Protocol::C_CrewList& pkt);
    static void HandleJoinCrewReq(std::shared_ptr<ClientSession> session, const Protocol::C_JoinCrewReq& pkt);
    static void HandleJoinCrewAcceptReq(std::shared_ptr<ClientSession> session, const Protocol::C_JoinCrewAccept& pkt);
    static void HandleCrewMemberListReq(std::shared_ptr<ClientSession> session, const Protocol::C_CrewMemberList& pkt);
    static void HandleKickCrewMemberReq(std::shared_ptr<ClientSession> session, const Protocol::C_KickCrewMember& pkt);
    static void HandleLeaveCrewReq(std::shared_ptr<ClientSession> session, const Protocol::C_LeaveCrew& pkt);
    static void HandleUpgradeHardwareReq(std::shared_ptr<ClientSession> session,
                                         const Protocol::C_UpgradeHardware& pkt);
};