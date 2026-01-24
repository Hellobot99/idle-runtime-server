#include "Command.h"

#include <iostream>

#include "../Game/GameLogic.h"
#include "../Game/Object/RoomManager.h"
#include "../Game/Object/UserManager.h"
#include "../Gen/Protocol.pb.h"
#include "../Persistence/PersistenceManager.h"
#include "Server.h"

extern Server* g_Server;

void LoginSuccessCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;  // 세션이 이미 끊겼으면 무시

    // 1. [핵심] 이미 접속 중인지 확인 (Reject 정책)
    auto existingUser = logic.GetUserManager()->FindUser(playerId_);
    if (existingUser != nullptr) {
        // 이미 접속 중이라면 -> 로그인 실패 처리
        Protocol::S_Login res;
        res.set_success(false);
        res.set_player_uid(0);
        res.set_message("이미 접속 중인 계정입니다.");

        session->Send(Protocol::PacketId::S_LOGIN, res);

        std::cout << "[Login Fail] Duplicate Login Blocked: " << nickname_ << " (UID: " << playerId_ << ")"
                  << std::endl;
        return;
    }

    // --- 아래는 기존과 동일 (접속 허용 로직) ---

    // 2. 세션 정보 갱신
    session->SetPlayerId(playerId_);
    session->SetNickname(nickname_);

    // 3. User 객체 생성
    auto newUser = std::make_shared<User>(playerId_, nickname_, session);

    // 4. UserManager에 등록
    logic.GetUserManager()->AddUser(newUser);

    // 5. 성공 패킷 전송
    Protocol::S_Login res;
    res.set_success(true);
    res.set_player_uid(playerId_);
    res.set_message("Login Success");
    newUser->Send(Protocol::PacketId::S_LOGIN, res);
}

void LogoutCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    uint64_t playerId = 0;

    if (session) {
        playerId = session->GetPlayerId();
    }

    if (playerId != 0) {
        std::cout << "[Command] Logout Process for Player: " << playerId << std::endl;

        // 1. 방 나가기 처리
        int32_t roomId = session->GetRoomId();
        if (roomId != 0) {
            auto room = logic.GetRoomManager()->GetRoom(roomId);
            if (room) room->Leave(sessionId_);
        }

        // 2. UserManager에서 제거 (가장 중요)
        logic.GetUserManager()->RemoveUser(playerId);
    }
}
void ChatCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user) return;

    // 공통 응답 패킷 준비
    Protocol::S_Chat res;
    res.set_player_uid(user->GetPlayerId());
    res.set_nickname(user->GetNickname());
    res.set_message(message_);
    res.set_type(type_);  // 요청받은 타입 그대로 설정

    switch (type_) {
        // 1. 일반 채팅 (같은 방 사람들에게만)
        case Protocol::ChatType::CHAT_TYPE_NORMAL: {
            int32_t roomId = user->GetRoomId();
            auto room = logic.GetRoomManager()->GetRoom(roomId);
            if (room) room->Broadcast(Protocol::PacketId::S_CHAT, res);

            break;
        }

        // 2. 크루 채팅 (길드원에게만)
        case Protocol::ChatType::CHAT_TYPE_CREW: {
            int32_t crewId = user->GetCrewId();
            if (crewId == 0) return;

            auto crew = logic.GetCrewManager()->GetCrew(crewId);
            if (crew) {
                crew->Broadcast(Protocol::PacketId::S_CHAT, res, logic.GetUserManager());
            }
            break;
        }

        // 3. 전체 채팅 (서버 접속자 전원에게)
        case Protocol::ChatType::CHAT_TYPE_GLOBAL: {
            logic.GetUserManager()->Broadcast(Protocol::PacketId::S_CHAT, res);
            break;
        }

        default:
            break;
    }
}

// ---------------------------------------------------------
// [신규] 귓속말 커맨드
// ---------------------------------------------------------
void WhisperCommand::Execute(GameLogic& logic) {
    auto myUser = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!myUser) return;

    // 1. 상대방 찾기 (닉네임으로)
    auto targetUser = logic.GetUserManager()->FindUserByNickname(targetNick_);

    if (targetUser) {
        // A. 상대방에게 전송 (받은 사람 입장)
        Protocol::S_Whisper pktToTarget;
        pktToTarget.set_is_send(false);  // 받음
        pktToTarget.set_other_uid(myUser->GetPlayerId());
        pktToTarget.set_other_nickname(myUser->GetNickname());
        pktToTarget.set_message(message_);
        targetUser->Send(Protocol::PacketId::S_WHISPER, pktToTarget);

        // B. 나에게 전송 (보낸 사람 입장 - 채팅창에 표시용)
        Protocol::S_Whisper pktToMe;
        pktToMe.set_is_send(true);  // 보냄
        pktToMe.set_other_uid(targetUser->GetPlayerId());
        pktToMe.set_other_nickname(targetUser->GetNickname());
        pktToMe.set_message(message_);
        myUser->Send(Protocol::PacketId::S_WHISPER, pktToMe);
    } else {
        // 상대방 없음 -> 시스템 메시지로 알림
        Protocol::S_Chat sysMsg;
        sysMsg.set_message("현재 접속 중인 유저가 아닙니다.");
        sysMsg.set_type(Protocol::ChatType::CHAT_TYPE_SYSTEM);
        myUser->Send(Protocol::PacketId::S_CHAT, sysMsg);
    }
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

// 1. 크루 생성
void CreateCrewCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_CreateCrew res;

    // 이미 크루에 가입되어 있는지 확인
    if (user->GetCrewId() != 0) {
        res.set_success(false);
        res.set_message("이미 가입된 크루가 있습니다.");
        user->Send(Protocol::PacketId::S_CREATE_CREW, res);
        return;
    }

    // 크루 매니저를 통해 실제 생성
    auto newCrew = logic.GetCrewManager()->CreateCrew(name_, user->GetPlayerId());
    if (newCrew) {
        user->SetCrewId(newCrew->GetCrewId());
        // user->SetCrewRole(Protocol::CrewRole::ROLE_MASTER); // 역할 설정이 필요하다면 추가

        res.set_success(true);
        res.set_crew_id(newCrew->GetCrewId());
        res.set_name(newCrew->GetName());
        res.set_message("크루가 성공적으로 생성되었습니다.");
    } else {
        res.set_success(false);
        res.set_message("크루 생성에 실패했습니다 (중복된 이름 등).");
    }

    user->Send(Protocol::PacketId::S_CREATE_CREW, res);
}

// 2. 크루 목록 조회
void CrewListCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user) return;

    Protocol::S_CrewList res;
    // CrewManager에서 목록을 가져오는 함수가 필요합니다 (GetCrewListPacket 등)
    // 여기서는 간단히 로직 흐름만 기술합니다.
    // logic.GetCrewManager()->FillCrewListPacket(res, keyword_);

    user->Send(Protocol::PacketId::S_CREW_LIST, res);
}

// 3. 가입 신청 (유저 -> 서버)
void JoinCrewReqCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user) return;

    Protocol::S_JoinCrewReq res;

    auto crew = logic.GetCrewManager()->GetCrew(crewId_);
    if (!crew) {
        res.set_success(false);
        res.set_message("존재하지 않는 크루입니다.");
        user->Send(Protocol::PacketId::S_JOIN_CREW_REQ, res);
        return;
    }

    // 실제 서비스라면 여기서 '가입 대기 목록'에 추가하는 로직이 들어갑니다.
    // 일단 지금은 즉시 가입으로 처리하거나 신청 완료 메시지만 보냅니다.
    res.set_success(true);
    res.set_message("가입 신청을 보냈습니다. (길드장의 승인을 기다리세요)");
    user->Send(Protocol::PacketId::S_JOIN_CREW_REQ, res);

    // 길드장에게 알림을 보내는 로직 추가 가능
}

// 4. 가입 승인/거절 (길드장 -> 서버)
void JoinCrewAcceptCommand::Execute(GameLogic& logic) {
    auto masterUser = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!masterUser) return;

    // 길드장 권한 체크 로직 필요...
    int32_t crewId = masterUser->GetCrewId();
    auto crew = logic.GetCrewManager()->GetCrew(crewId);

    if (isAccept_ && crew) {
        // 신청한 유저 찾기
        auto targetUser = logic.GetUserManager()->FindUser(targetUid_);
        if (targetUser) {
            crew->AddMember(targetUid_);
            targetUser->SetCrewId(crewId);

            // 타겟 유저에게 알림
            Protocol::S_JoinCrewAccept res;
            res.set_success(true);
            res.set_is_accept(true);
            res.set_target_nickname(targetUser->GetNickname());
            targetUser->Send(Protocol::PacketId::S_JOIN_CREW_ACCEPT, res);
        }
    }
}

// 5. 멤버 목록 조회
void CrewMemberListCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user || user->GetCrewId() == 0) return;

    auto crew = logic.GetCrewManager()->GetCrew(user->GetCrewId());
    if (crew) {
        Protocol::S_CrewMemberList res;
        res.set_crew_id(crew->GetCrewId());

        // Crew 객체 내부의 멤버 ID 목록을 순회하며 패킷 채우기
        // logic.GetUserManager()를 사용해 온라인 여부를 체크할 수 있습니다.
        user->Send(Protocol::PacketId::S_CREW_MEMBER_LIST, res);
    }
}

// 6. 크루 멤버 추방
void KickCrewMemberCommand::Execute(GameLogic& logic) {
    auto masterUser = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!masterUser) return;

    auto crew = logic.GetCrewManager()->GetCrew(masterUser->GetCrewId());
    if (crew) {
        // 추방 로직 (권한 확인 필요)
        crew->RemoveMember(targetUid_);

        auto targetUser = logic.GetUserManager()->FindUser(targetUid_);
        if (targetUser) {
            targetUser->SetCrewId(0);
        }

        Protocol::S_KickCrewMember res;
        res.set_success(true);
        res.set_target_uid(targetUid_);
        masterUser->Send(Protocol::PacketId::S_KICK_CREW_MEMBER, res);
    }
}

// 7. 크루 탈퇴
void LeaveCrewCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user || user->GetCrewId() == 0) return;

    int32_t crewId = user->GetCrewId();
    auto crew = logic.GetCrewManager()->GetCrew(crewId);
    if (crew) {
        crew->RemoveMember(user->GetPlayerId());
        user->SetCrewId(0);

        Protocol::S_LeaveCrew res;
        res.set_success(true);
        res.set_message("크루에서 탈퇴하였습니다.");
        user->Send(Protocol::PacketId::S_LEAVE_CREW, res);
    }
}

void UpgradeCommand::Execute(GameLogic& logic) {
    // 예: CPU 업그레이드
    // logic.GetGrowthSystem()->TryUpgradeCPU(sessionId_);

    // DB 저장 (Write-Back)
    PersistenceManager::Instance().SaveHardwareGrowth(1, 2, 0);  // 테스트용 (id:1, cpu:2)
    std::cout << "[Upgrade] Hardware upgrade requested." << std::endl;
}
