#pragma once
#include "../Network/ClientSession.h"
#include "../Gen/Protocol.pb.h"

class PacketHandler {
public:
    static void HandlePacket(std::shared_ptr<ClientSession> session, uint16_t packetId, const char* buffer, uint16_t len);

    static void HandleLoginReq(std::shared_ptr<ClientSession> session, const Protocol::C_Login& pkt);
    static void HandleRegisterReq(std::shared_ptr<ClientSession> session, const Protocol::C_Register& pkt);
    static void HandleEnterGameReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterGame& pkt);
    static void HandleChatReq(std::shared_ptr<ClientSession> session, const Protocol::C_Chat& pkt);
};