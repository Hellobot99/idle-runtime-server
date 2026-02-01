#include "Command.h"

#include <algorithm>
#include <chrono>
#include <iostream>

#include "../Game/DataManager.h"
#include "../Game/GameLogic.h"
#include "../Game/Object/RoomManager.h"
#include "../Game/Object/UserManager.h"
#include "../Game/Systems/AchievementSystem.h"
#include "../Game/Systems/EconomySystem.h"
#include "../Game/Systems/GrowthSystem.h"
#include "../Game/Systems/LevelSystem.h"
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

    // 3-1. DB에서 로드한 crewId 설정
    if (crewId_ != 0) {
        newUser->SetCrewId(crewId_);
        std::cout << "[LoginSuccessCommand] User crewId set from DB - PlayerID: " << playerId_
                  << ", CrewID: " << crewId_ << std::endl;
    }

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

        // 1. 로그아웃 시간 저장 (오프라인 보상 계산용)
        int64_t logoutTime = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        PersistenceManager::Instance().SaveLastLogoutTime(playerId, logoutTime);

        // 2. 방 나가기 처리
        int32_t roomId = session->GetRoomId();
        if (roomId != 0) {
            auto room = logic.GetRoomManager()->GetRoom(roomId);
            if (room) room->Leave(sessionId_);
        }

        // 3. UserManager에서 제거 (가장 중요)
        logic.GetUserManager()->RemoveUser(playerId);
    }
}

// [구현] 데이터 로딩 완료 후 처리
void EnterGameLoadedCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    // 1. 유저 객체에 DB 데이터 반영 (메모리 동기화)
    user->SetCredits(data_.credits);
    user->SetCpuLevel(data_.hardware.cpuLevel);
    user->SetRamLevel(data_.hardware.ramLevel);
    user->SetNetworkLevel(data_.hardware.networkLevel);
    user->SetLevel(data_.level);
    user->SetExp(data_.exp);
    user->SetDia(data_.dia);

    // CPS 계산 시각 초기화 (0이면 현재 시각으로 설정)
    if (data_.lastCpsCalcTime == 0) {
        auto now = std::chrono::system_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        user->SetLastCpsCalcTime(ms);
        PersistenceManager::Instance().SaveUserCreditsAndTime(user->GetPlayerId(), user->GetCredits(), ms);
    } else {
        user->SetLastCpsCalcTime(data_.lastCpsCalcTime);
    }

    // 메가코프 데이터 반영
    user->SetCurrentStageId(data_.megaCorp.currentStageId);
    user->SetMaxClearedId(data_.megaCorp.maxClearedId);
    user->SetMegaCorpEntryTime(data_.megaCorp.entryTime);
    user->SetTotalCreditPerSec(data_.megaCorp.totalCreditPerSec);
    user->SetLastRewardTime(data_.megaCorp.lastRewardTime);

    // 툴 데이터 반영
    for (int toolId : data_.ownedTools) {
        user->AddOwnedTool(toolId);
    }
    for (int toolId : data_.equippedTools) {
        user->AddOwnedTool(toolId);  // 장착 중인 툴도 보유 목록에 있어야 함
        user->EquipTool(toolId);
    }

    // 악명 데이터 반영
    user->SetInfamyLevel(data_.infamyLevel);
    user->SetInfamyPoints(data_.infamyPoints);
    for (int skillId : data_.skills) {
        user->AddSkill(skillId);
    }

    // 일일 던전 데이터 반영
    user->SetDailyCreditClears(data_.dailyDungeon.creditClearCount);
    user->SetDailyToolClears(data_.dailyDungeon.toolClearCount);
    user->SetLastDungeonDate(data_.dailyDungeon.lastClearDate);

    // 업적 데이터 반영
    for (int achId : data_.completedAchievements) {
        user->AddCompletedAchievement(achId);
    }
    for (auto& [key, val] : data_.counters) {
        user->SetCounter(key, val);
    }

    // 로그인 카운터 증가 + 업적 체크
    user->AddCounter("LOGIN_COUNT", 1);
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "LOGIN_COUNT", user->GetCounter("LOGIN_COUNT"));
    if (logic.GetAchievementSystem()) {
        logic.GetAchievementSystem()->OnEvent(user, "ON_LOGIN");
    }

    // 2. 오프라인 보상 처리
    user->SetLastLogoutTime(data_.lastLogoutTime);
    if (logic.GetEconomySystem()) {
        auto offlineResult = logic.GetEconomySystem()->ProcessOfflineReward(user);
        if (offlineResult.hasReward) {
            // 오프라인 보상 패킷 전송
            Protocol::S_OfflineReward offlinePkt;
            offlinePkt.set_offline_seconds(offlineResult.offlineSeconds);
            offlinePkt.set_earned_credits(offlineResult.earnedCredits);
            offlinePkt.set_cps_used(offlineResult.cpsUsed);
            offlinePkt.set_efficiency(offlineResult.efficiency);

            // 시간 포맷팅 (예: "2h 30m")
            int hours = offlineResult.offlineSeconds / 3600;
            int minutes = (offlineResult.offlineSeconds % 3600) / 60;
            std::string timeMsg;
            if (hours > 0) {
                timeMsg = std::to_string(hours) + "h " + std::to_string(minutes) + "m";
            } else {
                timeMsg = std::to_string(minutes) + "m";
            }
            offlinePkt.set_message("Welcome back! " + timeMsg + " offline.");

            user->Send(Protocol::PacketId::S_OFFLINE_REWARD, offlinePkt);
        }

        // CPS 누적 크레딧 적용
        logic.GetEconomySystem()->ApplyAccumulatedCredits(user);
    }

    // 3. 응답 패킷 생성 (S_PLAYER_INFO)
    Protocol::S_PlayerInfo res;
    res.set_player_uid(user->GetPlayerId());
    res.set_nickname(user->GetNickname());

    res.set_credits(user->GetCredits());
    res.set_dia(0);
    res.set_level(user->GetLevel());
    res.set_exp(user->GetExp());

    // 하드웨어 정보
    res.set_cpu_level(user->GetCpuLevel());
    res.set_ram_level(user->GetRamLevel());
    res.set_network_level(user->GetNetworkLevel());

    // 크루 정보
    res.set_crew_id(user->GetCrewId());
    if (user->GetCrewId() > 0) {
        auto crew = logic.GetCrewManager()->GetCrew(user->GetCrewId());
        if (crew) {
            res.set_crew_name(crew->GetName());
        }
    }

    // 툴 정보
    for (int toolId : user->GetOwnedTools()) {
        res.add_owned_tools(toolId);
    }
    for (int toolId : user->GetEquippedTools()) {
        res.add_equipped_tools(toolId);
    }

    // 위협도
    res.set_threat_level(user->CalculateThreatLevel());

    // 악명 정보
    res.set_infamy_level(user->GetInfamyLevel());
    res.set_infamy_points(user->GetInfamyPoints());
    for (int skillId : user->GetSkills()) {
        res.add_skills(skillId);
    }

    // 3. 전송
    user->Send(Protocol::PacketId::S_PLAYER_INFO, res);

    std::cout << "[EnterGame] User " << user->GetNickname() << " Loaded. Credits: " << user->GetCredits() << std::endl;
}

void ChatCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user) return;

    // 디버그 명령어: /gainexp <amount>
    if (message_.rfind("/gainexp ", 0) == 0) {
        try {
            int64_t expAmount = std::stoll(message_.substr(9));
            if (expAmount > 0) {
                logic.GetLevelSystem()->GainExp(user, expAmount);

                Protocol::S_Chat debugRes;
                debugRes.set_message("[DEBUG] +" + std::to_string(expAmount) + " EXP 획득!");
                debugRes.set_type(Protocol::ChatType::CHAT_TYPE_SYSTEM);
                user->Send(Protocol::PacketId::S_CHAT, debugRes);
                return;
            }
        } catch (...) {
            Protocol::S_Chat errRes;
            errRes.set_message("[ERROR] 사용법: /gainexp <amount>");
            errRes.set_type(Protocol::ChatType::CHAT_TYPE_SYSTEM);
            user->Send(Protocol::PacketId::S_CHAT, errRes);
            return;
        }
    }

    // 공통 응답 패킷 준비
    Protocol::S_Chat res;
    res.set_player_uid(user->GetPlayerId());
    res.set_nickname(user->GetNickname());
    res.set_message(message_);
    res.set_type(type_);  // 요청받은 타입 그대로 설정
    res.set_infamy_level(user->GetInfamyLevel());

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

    // 업적: 채팅 카운터
    user->AddCounter("TOTAL_CHATS", 1);
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "TOTAL_CHATS", user->GetCounter("TOTAL_CHATS"));
    if (logic.GetAchievementSystem()) {
        logic.GetAchievementSystem()->OnEvent(user, "ON_CHAT");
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
    if (!session) {
        std::cout << "[CreateCrewCommand] Session not found - SessionID: " << sessionId_ << std::endl;
        return;
    }

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) {
        std::cout << "[CreateCrewCommand] User not found - PlayerID: " << session->GetPlayerId() << std::endl;
        return;
    }

    std::cout << "[CreateCrewCommand] Execute - PlayerID: " << user->GetPlayerId()
              << ", Nickname: " << user->GetNickname() << ", CrewName: " << name_ << ", Notice: " << notice_
              << std::endl;

    // 이미 크루에 가입되어 있는지 확인
    if (user->GetCrewId() != 0) {
        Protocol::S_CreateCrew res;
        res.set_success(false);
        res.set_message("이미 가입된 크루가 있습니다.");
        user->Send(Protocol::PacketId::S_CREATE_CREW, res);
        return;
    }

    // 생성 조건: 레벨 10 이상
    if (user->GetLevel() < 10) {
        Protocol::S_CreateCrew res;
        res.set_success(false);
        res.set_message("크루 생성은 레벨 10 이상부터 가능합니다.");
        user->Send(Protocol::PacketId::S_CREATE_CREW, res);
        return;
    }

    // 생성 조건: 크레딧 10,000 소모
    if (!logic.GetEconomySystem()->SpendMoney(user, 10000)) {
        Protocol::S_CreateCrew res;
        res.set_success(false);
        res.set_message("크루 생성에 10,000 크레딧이 필요합니다.");
        user->Send(Protocol::PacketId::S_CREATE_CREW, res);
        return;
    }

    // 크루 매니저를 통해 실제 생성 (비동기 처리)
    std::cout << "[CreateCrewCommand] Forwarding to CrewManager - Name: " << name_ << std::endl;
    logic.GetCrewManager()->CreateCrew(name_, user->GetPlayerId(), notice_, sessionId_, logic.GetUserManager());
}

// 2. 크루 목록 조회
void CrewListCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user) {
        std::cout << "[CrewListCommand] User not found - SessionID: " << sessionId_ << std::endl;
        return;
    }

    std::cout << "[CrewListCommand] Execute - PlayerID: " << user->GetPlayerId() << ", Keyword: \"" << keyword_ << "\""
              << std::endl;

    Protocol::S_CrewList res;

    // 모든 크루 가져오기
    auto allCrews = logic.GetCrewManager()->GetAllCrews();

    std::cout << "[CrewListCommand] Total crews in manager: " << allCrews.size() << std::endl;

    // 검색어 필터링 (keyword가 비어있으면 전체 반환)
    for (const auto& crew : allCrews) {
        if (keyword_.empty() || crew->GetName().find(keyword_) != std::string::npos) {
            auto* crewInfo = res.add_crews();
            crewInfo->set_crew_id(crew->GetCrewId());
            crewInfo->set_name(crew->GetName());

            // 리더 닉네임 가져오기 (온라인인 경우에만 가능)
            std::string leaderName = "Leader";  // 기본값 (오프라인)
            auto leaderUser = logic.GetUserManager()->FindUser(crew->GetLeaderId());
            if (leaderUser) {
                leaderName = leaderUser->GetNickname();
            }
            crewInfo->set_master_name(leaderName);

            crewInfo->set_member_count(crew->GetMemberCount());
            crewInfo->set_notice(crew->GetNotice());

            std::cout << "[CrewListCommand] Added crew - ID: " << crew->GetCrewId() << ", Name: " << crew->GetName()
                      << ", Leader: " << leaderName << ", Members: " << crew->GetMemberCount() << std::endl;
        }
    }

    std::cout << "[CrewListCommand] Sending " << res.crews_size() << " crews to client" << std::endl;
    user->Send(Protocol::PacketId::S_CREW_LIST, res);
}

// 3. 가입 신청 (유저 -> 서버)
void JoinCrewReqCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user) {
        std::cout << "[JoinCrewReqCommand] User not found - SessionID: " << sessionId_ << std::endl;
        return;
    }

    std::cout << "[JoinCrewReqCommand] Execute - PlayerID: " << user->GetPlayerId()
              << ", Nickname: " << user->GetNickname() << ", TargetCrewID: " << crewId_ << std::endl;

    Protocol::S_JoinCrewReq res;

    auto crew = logic.GetCrewManager()->GetCrew(crewId_);
    if (!crew) {
        std::cout << "[JoinCrewReqCommand] Crew not found - CrewID: " << crewId_ << std::endl;
        res.set_success(false);
        res.set_message("존재하지 않는 크루입니다.");
        user->Send(Protocol::PacketId::S_JOIN_CREW_REQ, res);
        return;
    }

    // 실제 서비스라면 여기서 '가입 대기 목록'에 추가하는 로직이 들어갑니다.
    // 일단 지금은 즉시 가입으로 처리하거나 신청 완료 메시지만 보냅니다.
    std::cout << "[JoinCrewReqCommand] Join request sent - PlayerID: " << user->GetPlayerId() << ", CrewID: " << crewId_
              << ", CrewName: " << crew->GetName() << std::endl;
    res.set_success(true);
    res.set_message("가입 신청을 보냈습니다. (길드장의 승인을 기다리세요)");
    user->Send(Protocol::PacketId::S_JOIN_CREW_REQ, res);

    // 길드장에게 알림을 보내는 로직 추가 가능
}

// 4. 가입 승인/거절 (길드장 -> 서버)
void JoinCrewAcceptCommand::Execute(GameLogic& logic) {
    auto masterUser = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!masterUser) {
        std::cout << "[JoinCrewAcceptCommand] Master user not found - SessionID: " << sessionId_ << std::endl;
        return;
    }

    std::cout << "[JoinCrewAcceptCommand] Execute - MasterID: " << masterUser->GetPlayerId()
              << ", TargetUID: " << targetUid_ << ", IsAccept: " << (isAccept_ ? "true" : "false") << std::endl;

    int32_t crewId = masterUser->GetCrewId();
    auto crew = logic.GetCrewManager()->GetCrew(crewId);

    // 크루 존재 여부 확인
    if (!crew) {
        std::cout << "[JoinCrewAcceptCommand] Crew not found - MasterCrewID: " << crewId << std::endl;
        return;
    }

    // 크루장/간부 권한 확인
    if (!crew->IsLeaderOrSubMaster(masterUser->GetPlayerId())) {
        Protocol::S_JoinCrewAccept res;
        res.set_success(false);
        res.set_is_accept(false);
        res.set_target_nickname("");
        masterUser->Send(Protocol::PacketId::S_JOIN_CREW_ACCEPT, res);
        return;
    }

    if (isAccept_ && crew) {
        // 정원 체크
        if (crew->GetMemberCount() >= crew->GetMaxMemberCount()) {
            Protocol::S_JoinCrewAccept res;
            res.set_success(false);
            res.set_is_accept(false);
            res.set_target_nickname("");
            masterUser->Send(Protocol::PacketId::S_JOIN_CREW_ACCEPT, res);
            return;
        }

        // 신청한 유저 찾기
        auto targetUser = logic.GetUserManager()->FindUser(targetUid_);
        if (targetUser) {
            // 1. 메모리 업데이트
            crew->AddMember(targetUid_);
            targetUser->SetCrewId(crewId);
            std::cout << "[JoinCrewAcceptCommand] Member added - TargetID: " << targetUid_
                      << ", Nickname: " << targetUser->GetNickname() << ", CrewID: " << crewId << std::endl;

            // 2. DB 업데이트 (비동기)
            PersistenceManager::Instance().UpdateUserCrewId(targetUid_, crewId);
            std::cout << "[JoinCrewAcceptCommand] DB update request sent for TargetID: " << targetUid_ << std::endl;

            // 3. 타겟 유저에게 알림
            Protocol::S_JoinCrewAccept res;
            res.set_success(true);
            res.set_is_accept(true);
            res.set_target_nickname(targetUser->GetNickname());
            targetUser->Send(Protocol::PacketId::S_JOIN_CREW_ACCEPT, res);

            // 업적: 크루 가입
            if (logic.GetAchievementSystem()) {
                logic.GetAchievementSystem()->OnEvent(targetUser, "ON_CREW_JOIN");
            }
        } else {
            std::cout << "[JoinCrewAcceptCommand] Target user not found - TargetUID: " << targetUid_ << std::endl;
        }
    } else {
        if (!crew) {
            std::cout << "[JoinCrewAcceptCommand] Crew not found - MasterCrewID: " << crewId << std::endl;
        }
        if (!isAccept_) {
            std::cout << "[JoinCrewAcceptCommand] Request rejected by master - TargetUID: " << targetUid_ << std::endl;
        }
    }
}

// 5. 멤버 목록 조회
void CrewMemberListCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user || user->GetCrewId() == 0) {
        std::cout << "[CrewMemberListCommand] User not in crew - SessionID: " << sessionId_ << std::endl;
        return;
    }

    auto crew = logic.GetCrewManager()->GetCrew(user->GetCrewId());
    if (!crew) {
        std::cout << "[CrewMemberListCommand] Crew not found - CrewID: " << user->GetCrewId() << std::endl;
        return;
    }

    std::cout << "[CrewMemberListCommand] Execute - PlayerID: " << user->GetPlayerId()
              << ", CrewID: " << crew->GetCrewId() << ", CrewName: " << crew->GetName() << std::endl;

    Protocol::S_CrewMemberList res;
    res.set_crew_id(crew->GetCrewId());

    // 크루 멤버 ID 목록 가져오기
    auto memberIds = crew->GetMemberIds();
    std::cout << "[CrewMemberListCommand] Total members: " << memberIds.size() << std::endl;

    // 각 멤버에 대해 정보 추가
    for (uint64_t memberId : memberIds) {
        auto* memberInfo = res.add_members();
        memberInfo->set_player_uid(memberId);
        memberInfo->set_role(crew->GetMemberRole(memberId));

        // UserManager에서 온라인 여부 확인
        auto memberUser = logic.GetUserManager()->FindUser(memberId);
        if (memberUser) {
            memberInfo->set_nickname(memberUser->GetNickname());
            memberInfo->set_is_online(true);
            memberInfo->set_level(memberUser->GetLevel());
            memberInfo->set_infamy_level(memberUser->GetInfamyLevel());
        } else {
            memberInfo->set_nickname("Offline User");
            memberInfo->set_is_online(false);
            memberInfo->set_level(0);
        }
    }

    std::cout << "[CrewMemberListCommand] Sending " << res.members_size() << " members to client" << std::endl;
    user->Send(Protocol::PacketId::S_CREW_MEMBER_LIST, res);
}

// 6. 크루 멤버 추방
void KickCrewMemberCommand::Execute(GameLogic& logic) {
    auto masterUser = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!masterUser) {
        std::cout << "[KickCrewMemberCommand] Master user not found - SessionID: " << sessionId_ << std::endl;
        return;
    }

    std::cout << "[KickCrewMemberCommand] Execute - MasterID: " << masterUser->GetPlayerId()
              << ", MasterCrewID: " << masterUser->GetCrewId() << ", TargetUID: " << targetUid_ << std::endl;

    auto crew = logic.GetCrewManager()->GetCrew(masterUser->GetCrewId());
    if (!crew) {
        std::cout << "[KickCrewMemberCommand] Crew not found - MasterCrewID: " << masterUser->GetCrewId() << std::endl;
        return;
    }

    // 크루장/간부 권한 확인
    if (!crew->IsLeaderOrSubMaster(masterUser->GetPlayerId())) {
        Protocol::S_KickCrewMember res;
        res.set_success(false);
        res.set_target_uid(targetUid_);
        res.set_message("추방 권한이 없습니다.");
        masterUser->Send(Protocol::PacketId::S_KICK_CREW_MEMBER, res);
        return;
    }

    // 자기 자신을 추방할 수 없음
    if (targetUid_ == masterUser->GetPlayerId()) {
        std::cout << "[KickCrewMemberCommand] Cannot kick self - MasterID: " << masterUser->GetPlayerId() << std::endl;
        Protocol::S_KickCrewMember res;
        res.set_success(false);
        res.set_target_uid(targetUid_);
        masterUser->Send(Protocol::PacketId::S_KICK_CREW_MEMBER, res);
        return;
    }

    std::cout << "[KickCrewMemberCommand] Processing kick - CrewID: " << crew->GetCrewId()
              << ", CrewName: " << crew->GetName() << std::endl;

    // 1. 메모리 업데이트
    crew->RemoveMember(targetUid_);
    std::cout << "[KickCrewMemberCommand] Member removed from crew memory - TargetUID: " << targetUid_ << std::endl;

    auto targetUser = logic.GetUserManager()->FindUser(targetUid_);
    if (targetUser) {
        targetUser->SetCrewId(0);
        std::cout << "[KickCrewMemberCommand] Target user's crewId reset - TargetUID: " << targetUid_
                  << ", Nickname: " << targetUser->GetNickname() << std::endl;
    } else {
        std::cout << "[KickCrewMemberCommand] Target user not online - TargetUID: " << targetUid_ << std::endl;
    }

    // 2. DB 업데이트 (비동기)
    PersistenceManager::Instance().RemoveCrewMember(targetUid_);
    std::cout << "[KickCrewMemberCommand] DB update request sent for TargetUID: " << targetUid_ << std::endl;

    // 3. 응답 전송
    Protocol::S_KickCrewMember res;
    res.set_success(true);
    res.set_target_uid(targetUid_);
    masterUser->Send(Protocol::PacketId::S_KICK_CREW_MEMBER, res);
    std::cout << "[KickCrewMemberCommand] Kick completed - TargetUID: " << targetUid_ << std::endl;
}

// 7. 크루 탈퇴
void LeaveCrewCommand::Execute(GameLogic& logic) {
    auto user = logic.GetUserManager()->FindUser(g_Server->GetSession(sessionId_)->GetPlayerId());
    if (!user) {
        std::cout << "[LeaveCrewCommand] User not found - SessionID: " << sessionId_ << std::endl;
        return;
    }

    if (user->GetCrewId() == 0) {
        std::cout << "[LeaveCrewCommand] User not in any crew - PlayerID: " << user->GetPlayerId() << std::endl;
        return;
    }

    int32_t crewId = user->GetCrewId();
    std::cout << "[LeaveCrewCommand] Execute - PlayerID: " << user->GetPlayerId()
              << ", Nickname: " << user->GetNickname() << ", CrewID: " << crewId << std::endl;

    auto crew = logic.GetCrewManager()->GetCrew(crewId);
    if (crew) {
        uint64_t playerId = user->GetPlayerId();
        std::string crewName = crew->GetName();

        std::cout << "[LeaveCrewCommand] Leaving crew - CrewName: " << crewName << ", PlayerID: " << playerId
                  << std::endl;

        // 1. 메모리 업데이트
        crew->RemoveMember(playerId);
        user->SetCrewId(0);
        std::cout << "[LeaveCrewCommand] Memory updated - PlayerID: " << playerId << " removed from CrewID: " << crewId
                  << std::endl;

        // 2. DB 업데이트 (비동기)
        PersistenceManager::Instance().RemoveCrewMember(playerId);
        std::cout << "[LeaveCrewCommand] DB update request sent for PlayerID: " << playerId << std::endl;

        // 3. 응답 전송
        Protocol::S_LeaveCrew res;
        res.set_success(true);
        res.set_message("크루에서 탈퇴하였습니다.");
        user->Send(Protocol::PacketId::S_LEAVE_CREW, res);
        std::cout << "[LeaveCrewCommand] Leave completed - PlayerID: " << playerId << ", Left CrewName: " << crewName
                  << std::endl;
    } else {
        std::cout << "[LeaveCrewCommand] Crew not found - CrewID: " << crewId << std::endl;
    }
}

// 8. 크루 기부
void CrewDonateCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_CrewDonate res;

    // 크루 소속 확인
    int32_t crewId = user->GetCrewId();
    if (crewId == 0) {
        res.set_success(false);
        res.set_message("소속된 크루가 없습니다.");
        user->Send(Protocol::PacketId::S_CREW_DONATE, res);
        return;
    }

    // 최소 기부 금액 체크
    if (amount_ < 100) {
        res.set_success(false);
        res.set_message("최소 기부 금액은 100 크레딧입니다.");
        user->Send(Protocol::PacketId::S_CREW_DONATE, res);
        return;
    }

    auto crew = logic.GetCrewManager()->GetCrew(crewId);
    if (!crew) {
        res.set_success(false);
        res.set_message("크루 정보를 찾을 수 없습니다.");
        user->Send(Protocol::PacketId::S_CREW_DONATE, res);
        return;
    }

    // 1. 크레딧 차감 (CPS 누적 크레딧 포함)
    if (!logic.GetEconomySystem()->SpendMoney(user, amount_)) {
        res.set_success(false);
        res.set_message("크레딧이 부족합니다.");
        user->Send(Protocol::PacketId::S_CREW_DONATE, res);
        return;
    }

    // 2. 크루 경험치/레벨 갱신
    int32_t levelUps = crew->AddDonation(amount_);

    // 3. 크루 기부 정보 DB 저장 (크레딧은 EconomySystem::SpendMoney에서 이미 저장됨)
    PersistenceManager::Instance().SaveCrewDonation(crewId, crew->GetCrewLevel(), crew->GetCrewExp(),
                                                    crew->GetTotalDonations());

    // 4. 응답 전송
    res.set_success(true);
    res.set_message("기부 완료! +" + std::to_string(amount_) + " 크레딧");
    res.set_my_total_donated(amount_);  // 이번 기부액 (누적은 DB에서 관리)
    res.set_crew_level(crew->GetCrewLevel());
    res.set_crew_exp(crew->GetCrewExp());
    user->Send(Protocol::PacketId::S_CREW_DONATE, res);

    std::cout << "[CrewDonate] PlayerID: " << user->GetPlayerId() << " donated " << amount_
              << " credits to CrewID: " << crewId << " (Level: " << crew->GetCrewLevel()
              << ", Exp: " << crew->GetCrewExp() << "/" << crew->GetExpToNext() << ")" << std::endl;

    // 5. 레벨업 시 크루 전체에 알림
    if (levelUps > 0) {
        Protocol::S_Chat notice;
        notice.set_nickname("SYSTEM");
        notice.set_message("[크루] " + user->GetNickname() + "님의 기부로 크루 레벨이 " +
                           std::to_string(crew->GetCrewLevel()) + "로 상승했습니다!");
        notice.set_type(Protocol::CHAT_TYPE_CREW);
        crew->Broadcast(Protocol::PacketId::S_CHAT, notice, logic.GetUserManager());
        std::cout << "[CrewDonate] Crew level up! CrewID: " << crewId << " -> Level " << crew->GetCrewLevel()
                  << std::endl;

        // 업적: 크루 레벨업
        if (logic.GetAchievementSystem()) {
            logic.GetAchievementSystem()->OnEvent(user, "ON_CREW_LEVELUP");
        }
    }

    // 업적: 기부 카운터
    user->AddCounter("DONATE_COUNT", 1);
    user->AddCounter("TOTAL_DONATION", amount_);
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "DONATE_COUNT", user->GetCounter("DONATE_COUNT"));
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "TOTAL_DONATION",
                                               user->GetCounter("TOTAL_DONATION"));
    if (logic.GetAchievementSystem()) {
        logic.GetAchievementSystem()->OnEvent(user, "ON_CREW_DONATE");
    }
}

void UpgradeHardwareCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (session) {
        auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
        if (user) {
            int32_t prevLevel = (type_ == 1)   ? user->GetCpuLevel()
                                : (type_ == 2) ? user->GetRamLevel()
                                               : user->GetNetworkLevel();
            logic.GetGrowthSystem()->TryUpgrade(user, type_);
            int32_t newLevel = (type_ == 1)   ? user->GetCpuLevel()
                               : (type_ == 2) ? user->GetRamLevel()
                                              : user->GetNetworkLevel();
            if (newLevel > prevLevel && logic.GetAchievementSystem()) {
                logic.GetAchievementSystem()->OnEvent(user, "ON_UPGRADE_HW");
            }
        }
    }
}

// 9. 크루 상세 정보 조회
void CrewInfoCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    int32_t crewId = user->GetCrewId();
    if (crewId == 0) {
        // 크루 미소속 시 빈 응답
        Protocol::S_CrewInfo res;
        res.set_crew_id(0);
        user->Send(Protocol::PacketId::S_CREW_INFO, res);
        return;
    }

    auto crew = logic.GetCrewManager()->GetCrew(crewId);
    if (!crew) return;

    Protocol::S_CrewInfo res;
    res.set_crew_id(crew->GetCrewId());
    res.set_name(crew->GetName());
    res.set_crew_level(crew->GetCrewLevel());
    res.set_crew_exp(crew->GetCrewExp());
    res.set_exp_to_next(crew->GetExpToNext());
    res.set_total_donations(crew->GetTotalDonations());
    res.set_member_count(crew->GetMemberCount());
    res.set_max_member_count(crew->GetMaxMemberCount());
    res.set_notice(crew->GetNotice());

    auto* buffs = res.mutable_buffs();
    auto crewBuffs = crew->CalculateBuffs();
    buffs->set_hacking_speed_bonus(crewBuffs.hacking_speed_bonus());
    buffs->set_cps_bonus(crewBuffs.cps_bonus());
    buffs->set_credit_bonus(crewBuffs.credit_bonus());
    buffs->set_drop_rate_bonus(crewBuffs.drop_rate_bonus());

    user->Send(Protocol::PacketId::S_CREW_INFO, res);
}

// 10. 크루 랭킹
void CrewRankingCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto allCrews = logic.GetCrewManager()->GetAllCrews();

    // 레벨 내림차순, 같으면 총 기부 내림차순 정렬
    std::sort(allCrews.begin(), allCrews.end(), [](const std::shared_ptr<Crew>& a, const std::shared_ptr<Crew>& b) {
        if (a->GetCrewLevel() != b->GetCrewLevel()) return a->GetCrewLevel() > b->GetCrewLevel();
        return a->GetTotalDonations() > b->GetTotalDonations();
    });

    Protocol::S_CrewRanking res;
    int rank = 1;
    for (const auto& crew : allCrews) {
        if (rank > 50) break;  // 상위 50개만
        auto* info = res.add_rankings();
        info->set_rank(rank++);
        info->set_crew_id(crew->GetCrewId());
        info->set_crew_name(crew->GetName());
        info->set_crew_level(crew->GetCrewLevel());
        info->set_member_count(crew->GetMemberCount());
        info->set_total_donations(crew->GetTotalDonations());
    }

    user->Send(Protocol::PacketId::S_CREW_RANKING, res);
}

// 11. 크루 공지 수정
void UpdateCrewNoticeCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_UpdateCrewNotice res;

    int32_t crewId = user->GetCrewId();
    if (crewId == 0) {
        res.set_success(false);
        res.set_message("소속된 크루가 없습니다.");
        user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);
        return;
    }

    auto crew = logic.GetCrewManager()->GetCrew(crewId);
    if (!crew) {
        res.set_success(false);
        res.set_message("크루 정보를 찾을 수 없습니다.");
        user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);
        return;
    }

    // 크루장/간부만 공지 수정 가능
    if (!crew->IsLeaderOrSubMaster(user->GetPlayerId())) {
        res.set_success(false);
        res.set_message("공지 수정 권한이 없습니다.");
        user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);
        return;
    }

    // 공지 길이 제한
    if (notice_.length() > 200) {
        res.set_success(false);
        res.set_message("공지는 200자 이하로 입력해주세요.");
        user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);
        return;
    }

    // 메모리 업데이트
    crew->SetNotice(notice_);

    // DB 비동기 저장
    PersistenceManager::Instance().SaveCrewNotice(crewId, notice_);

    res.set_success(true);
    res.set_message("공지가 수정되었습니다.");
    user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);

    std::cout << "[CrewNotice] CrewID: " << crewId << " notice updated by " << user->GetNickname() << std::endl;
}

// 12. 크루 역할 변경
void ChangeCrewRoleCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_ChangeCrewRole res;

    int32_t crewId = user->GetCrewId();
    if (crewId == 0) {
        res.set_success(false);
        res.set_message("소속된 크루가 없습니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    auto crew = logic.GetCrewManager()->GetCrew(crewId);
    if (!crew) {
        res.set_success(false);
        res.set_message("크루 정보를 찾을 수 없습니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    // 크루장만 역할 변경 가능
    if (crew->GetLeaderId() != user->GetPlayerId()) {
        res.set_success(false);
        res.set_message("역할 변경은 크루장만 가능합니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    // 자기 자신의 역할은 변경 불가
    if (targetUid_ == user->GetPlayerId()) {
        res.set_success(false);
        res.set_message("자신의 역할은 변경할 수 없습니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    // 대상이 크루원인지 확인
    if (!crew->IsMember(targetUid_)) {
        res.set_success(false);
        res.set_message("해당 유저는 크루원이 아닙니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    // MEMBER 또는 SUB_MASTER만 설정 가능 (MASTER는 변경 불가)
    if (newRole_ != Protocol::ROLE_MEMBER && newRole_ != Protocol::ROLE_SUB_MASTER) {
        res.set_success(false);
        res.set_message("일반/간부 역할만 지정할 수 있습니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    auto newRole = static_cast<Protocol::CrewRole>(newRole_);

    // 메모리 업데이트
    crew->SetMemberRole(targetUid_, newRole);

    // DB 비동기 저장
    PersistenceManager::Instance().UpdateUserCrewRole(targetUid_, newRole_);

    std::string roleName = (newRole_ == Protocol::ROLE_SUB_MASTER) ? "간부" : "일반";
    res.set_success(true);
    res.set_message("역할이 " + roleName + "(으)로 변경되었습니다.");
    user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);

    std::cout << "[CrewRole] TargetUID: " << targetUid_ << " -> " << roleName << " by " << user->GetNickname()
              << std::endl;
}

// =============================================================
// [6] 툴 시스템
// =============================================================

#include "../Game/DataManager.h"

// 1. 보유 툴 목록 조회
void ToolListCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_ToolList res;

    // 보유 툴 목록 (ToolInfo 형태)
    for (int toolId : user->GetOwnedTools()) {
        auto* info = res.add_tools();
        info->set_tool_id(toolId);
        // 장착 여부 확인
        const auto& equipped = user->GetEquippedTools();
        bool isEquipped = std::find(equipped.begin(), equipped.end(), toolId) != equipped.end();
        info->set_is_equipped(isEquipped);
    }

    // 장착 순서
    for (int toolId : user->GetEquippedTools()) {
        res.add_equipped_tools(toolId);
    }

    // 최대 슬롯 수
    res.set_max_slots(user->GetMaxToolSlots());

    user->Send(Protocol::PacketId::S_TOOL_LIST, res);
}

// 2. 툴 구매
void BuyToolCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_BuyTool res;
    res.set_tool_id(toolId_);

    // 이미 보유 중인지 확인
    if (user->HasTool(toolId_)) {
        res.set_success(false);
        res.set_remain_credits(user->GetCredits());
        res.set_message("이미 보유한 툴입니다.");
        user->Send(Protocol::PacketId::S_BUY_TOOL, res);
        return;
    }

    // 툴 데이터 조회
    const ToolData* toolData = DataManager::Instance().GetTool(toolId_);
    if (!toolData) {
        res.set_success(false);
        res.set_remain_credits(user->GetCredits());
        res.set_message("존재하지 않는 툴입니다.");
        user->Send(Protocol::PacketId::S_BUY_TOOL, res);
        return;
    }

    // 구매 처리 (CPS 누적 크레딧 포함하여 차감)
    if (!logic.GetEconomySystem()->SpendMoney(user, toolData->price)) {
        res.set_success(false);
        res.set_remain_credits(user->GetCredits());
        res.set_message("크레딧이 부족합니다.");
        user->Send(Protocol::PacketId::S_BUY_TOOL, res);
        return;
    }

    user->AddOwnedTool(toolId_);

    // DB 저장
    PersistenceManager::Instance().AddUserTool(user->GetPlayerId(), toolId_);

    res.set_success(true);
    res.set_remain_credits(user->GetCredits());
    res.set_message("구매 완료!");
    user->Send(Protocol::PacketId::S_BUY_TOOL, res);

    std::cout << "[Tool] User " << user->GetNickname() << " bought Tool " << toolId_ << std::endl;

    // 업적: 툴 획득
    if (logic.GetAchievementSystem()) {
        logic.GetAchievementSystem()->OnEvent(user, "ON_OBTAIN_TOOL");
    }
}

// 3. 툴 장착
void EquipToolCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_EquipTool res;
    res.set_tool_id(toolId_);

    // 보유 여부 확인
    if (!user->HasTool(toolId_)) {
        res.set_success(false);
        res.set_message("보유하지 않은 툴입니다.");
        user->Send(Protocol::PacketId::S_EQUIP_TOOL, res);
        return;
    }

    // 장착 시도
    if (!user->EquipTool(toolId_)) {
        res.set_success(false);
        res.set_message("장착에 실패했습니다. (이미 장착 중이거나 슬롯 부족)");
        user->Send(Protocol::PacketId::S_EQUIP_TOOL, res);
        return;
    }

    // DB 저장
    PersistenceManager::Instance().SaveEquippedTools(
        user->GetPlayerId(), std::vector<int>(user->GetEquippedTools().begin(), user->GetEquippedTools().end()));

    res.set_success(true);
    res.set_message("장착 완료!");
    for (int id : user->GetEquippedTools()) {
        res.add_equipped_tools(id);
    }
    user->Send(Protocol::PacketId::S_EQUIP_TOOL, res);

    std::cout << "[Tool] User " << user->GetNickname() << " equipped Tool " << toolId_ << std::endl;
}

// 4. 툴 장착 해제
void UnequipToolCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_UnequipTool res;
    res.set_tool_id(toolId_);

    // 장착 해제 시도
    if (!user->UnequipTool(toolId_)) {
        res.set_success(false);
        res.set_message("장착 해제에 실패했습니다. (장착되지 않은 툴)");
        user->Send(Protocol::PacketId::S_UNEQUIP_TOOL, res);
        return;
    }

    // DB 저장
    PersistenceManager::Instance().SaveEquippedTools(
        user->GetPlayerId(), std::vector<int>(user->GetEquippedTools().begin(), user->GetEquippedTools().end()));

    res.set_success(true);
    res.set_message("장착 해제 완료!");
    for (int id : user->GetEquippedTools()) {
        res.add_equipped_tools(id);
    }
    user->Send(Protocol::PacketId::S_UNEQUIP_TOOL, res);

    std::cout << "[Tool] User " << user->GetNickname() << " unequipped Tool " << toolId_ << std::endl;
}

// =============================================================
// [7] 메가코프 시스템
// =============================================================

#include "../Game/Systems/MegaCorpSystem.h"

// 1. 메가코프 입장
void EnterMegaCorpCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto megaCorpSystem = logic.GetMegaCorpSystem();
    if (!megaCorpSystem) return;

    // 입장 처리
    auto result = megaCorpSystem->EnterStage(user, stageId_);

    // 응답 전송
    Protocol::S_EnterMegaCorp res;
    res.set_success(result.success);
    res.set_stage_id(result.stageId);
    res.set_stage_name(result.stageName);
    res.set_boss_hp(result.bossHp);
    res.set_time_limit(result.timeLimit);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_ENTER_MEGACORP, res);
}

// 2. 메가코프 클리어
void ClearMegaCorpCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto megaCorpSystem = logic.GetMegaCorpSystem();
    if (!megaCorpSystem) return;

    // 클리어 처리
    auto result = megaCorpSystem->ClearStage(user, stageId_, damageDealt_);

    // 응답 전송
    Protocol::S_ClearMegaCorp res;
    res.set_success(result.success);
    res.set_stage_id(result.stageId);
    res.set_is_first_clear(result.isFirstClear);
    res.set_reward_credit(result.rewardCredit);
    res.set_credit_per_sec(result.creditPerSec);
    res.set_next_stage_id(result.nextStageId);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_CLEAR_MEGACORP, res);

    // 업적: 스테이지 클리어
    if (result.success && logic.GetAchievementSystem()) {
        logic.GetAchievementSystem()->OnEvent(user, "ON_STAGE_CLEAR");
    }
}

// 3. 메가코프 실패/중단
void FailMegaCorpCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto megaCorpSystem = logic.GetMegaCorpSystem();
    if (!megaCorpSystem) return;

    // 실패 처리
    auto result = megaCorpSystem->FailStage(user, stageId_);

    // 응답 전송
    Protocol::S_FailMegaCorp res;
    res.set_success(result.success);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_FAIL_MEGACORP, res);
}

// 4. 메가코프 정보 조회
void MegaCorpInfoCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto megaCorpSystem = logic.GetMegaCorpSystem();
    if (!megaCorpSystem) return;

    // 정보 조회
    auto result = megaCorpSystem->GetInfo(user);

    // 응답 전송
    Protocol::S_MegaCorpInfo res;
    res.set_current_stage_id(result.currentStageId);
    res.set_max_cleared_id(result.maxClearedId);
    res.set_total_credit_per_sec(result.totalCreditPerSec);

    user->Send(Protocol::PacketId::S_MEGACORP_INFO, res);
}

// =============================================================
// [8] 악명 시스템 (신분 세탁)
// =============================================================

#include "../Game/Systems/InfamySystem.h"

// 1. 신분 세탁 (포맷)
void FormatCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto infamySystem = logic.GetInfamySystem();
    if (!infamySystem) return;

    auto result = infamySystem->Format(user);

    Protocol::S_Format res;
    res.set_success(result.success);
    res.set_new_infamy_level(result.newInfamyLevel);
    res.set_earned_points(result.earnedPoints);
    res.set_total_points(result.totalPoints);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_FORMAT, res);

    // 업적: 신분 세탁(환생)
    if (result.success && logic.GetAchievementSystem()) {
        user->AddCounter("PRESTIGE_COUNT", 1);
        PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "PRESTIGE_COUNT",
                                                   user->GetCounter("PRESTIGE_COUNT"));
        logic.GetAchievementSystem()->OnEvent(user, "ON_PRESTIGE");
    }
}

// 2. 악명 스킬 구매
void BuySkillCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto infamySystem = logic.GetInfamySystem();
    if (!infamySystem) return;

    auto result = infamySystem->BuySkill(user, skillId_);

    Protocol::S_BuySkill res;
    res.set_success(result.success);
    res.set_skill_id(result.skillId);
    res.set_remain_points(result.remainPoints);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_BUY_SKILL, res);
}

// =============================================================
// [9] 일일 던전 시스템
// =============================================================

#include "../Game/Systems/DailyDungeonSystem.h"

// 1. 던전 정보 조회
void DailyDungeonInfoCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto system = logic.GetDailyDungeonSystem();
    if (!system) return;

    system->CheckAndResetDaily(user);

    Protocol::S_DailyDungeonInfo res;
    res.set_credit_clears_left(system->GetRemainingClears(user, DailyDungeonSystem::DUNGEON_CREDIT));
    res.set_tool_clears_left(system->GetRemainingClears(user, DailyDungeonSystem::DUNGEON_TOOL));
    res.set_max_clears(DailyDungeonSystem::MAX_DAILY_CLEARS);

    user->Send(Protocol::PacketId::S_DAILY_DUNGEON_INFO, res);
}

// 2. 던전 입장
void EnterDailyDungeonCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto system = logic.GetDailyDungeonSystem();
    if (!system) return;

    auto result = system->EnterDungeon(user, dungeonType_, difficulty_);

    Protocol::S_EnterDailyDungeon res;
    res.set_success(result.success);
    res.set_dungeon_type(dungeonType_);
    res.set_difficulty(difficulty_);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_ENTER_DAILY_DUNGEON, res);
}

// 3. 던전 클리어
void ClearDailyDungeonCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto system = logic.GetDailyDungeonSystem();
    if (!system) return;

    auto result = system->ClearDungeon(user, dungeonType_, difficulty_);

    Protocol::S_ClearDailyDungeon res;
    res.set_success(result.success);
    res.set_dungeon_type(result.dungeonType);
    res.set_difficulty(result.difficulty);
    res.set_reward_credit(result.rewardCredit);
    for (int toolId : result.rewardTools) {
        res.add_reward_tools(toolId);
    }
    res.set_remaining_clears(result.remainingClears);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_CLEAR_DAILY_DUNGEON, res);
}

// =============================================================
// [10] 월드 이벤트 시스템
// =============================================================

#include "../Game/Systems/WorldEventSystem.h"

// 1. 활성 이벤트 조회
void WorldEventInfoCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto system = logic.GetWorldEventSystem();
    if (!system) return;

    auto events = system->GetActiveEvents();

    Protocol::S_WorldEventInfo res;
    auto now = std::chrono::steady_clock::now();
    for (const auto& event : events) {
        auto* data = res.add_active_events();
        data->set_event_id(event.eventId);
        data->set_event_type(event.eventType);
        data->set_event_name(event.eventName);
        data->set_description(event.description);
        data->set_credit_multiplier(event.creditMultiplier);
        data->set_drop_rate_multiplier(event.dropRateMultiplier);

        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - event.startTime).count();
        int32_t remaining = event.durationSeconds - static_cast<int32_t>(elapsed);
        data->set_remaining_seconds(remaining > 0 ? remaining : 0);
    }

    user->Send(Protocol::PacketId::S_WORLD_EVENT_INFO, res);
}

// =============================================================
// [11] 업적 시스템
// =============================================================

void AchievementListCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    auto achSystem = logic.GetAchievementSystem();
    if (!achSystem) return;

    auto& dm = DataManager::Instance();
    const auto& allAch = dm.GetAllAchievements();

    Protocol::S_AchievementList res;
    for (const auto& [id, ach] : allAch) {
        auto* info = res.add_achievements();
        info->set_id(ach.id);
        info->set_name(ach.name);
        info->set_description(ach.description);
        info->set_completed(user->IsAchievementCompleted(ach.id));
        info->set_current_value(achSystem->EvaluateCheckKey(user, ach.checkKey));
        info->set_target_value(static_cast<int64_t>(ach.targetValue));
        info->set_reward_type(ach.rewardType);
        info->set_reward_value(ach.rewardValue);
    }

    user->Send(Protocol::PacketId::S_ACHIEVEMENT_LIST, res);
}

void ChangeNicknameCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    // 1. 유효성 검사 (2~12글자)
    if (newNickname_.length() < 2 || newNickname_.length() > 12) {
        Protocol::S_ChangeNickname res;
        res.set_success(false);
        res.set_message("닉네임은 2~12자 사이여야 합니다.");
        user->Send(Protocol::PacketId::S_CHANGE_NICKNAME, res);
        return;
    }

    // 2. 비용 검사 (현재 0 다이아 설정)
    int32_t cost = 0;
    if (user->GetDia() < cost) {
        Protocol::S_ChangeNickname res;
        res.set_success(false);
        res.set_message("다이아가 부족합니다.");
        user->Send(Protocol::PacketId::S_CHANGE_NICKNAME, res);
        return;
    }

    // 3. DB에 변경 요청 (비동기)
    // 람다 캡처로 user(shared_ptr)를 잡아두어 안전하게 처리
    PersistenceManager::Instance().UpdateNickname(user->GetPlayerId(), newNickname_,
                                                  [user, newNickname = newNickname_, cost](bool success) {
                                                      if (!user) return;

                                                      Protocol::S_ChangeNickname res;
                                                      if (success) {
                                                          // [성공]
                                                          if (cost > 0)
                                                              user->SetDia(user->GetDia() - cost);  // 비용 차감
                                                          user->SetNickname(newNickname);  // 메모리상 닉네임 변경

                                                          res.set_success(true);
                                                          res.set_new_nickname(newNickname);
                                                          res.set_message("닉네임이 변경되었습니다.");
                                                      } else {
                                                          // [실패] (중복 등)
                                                          res.set_success(false);
                                                          res.set_message("이미 존재하는 닉네임입니다.");
                                                      }
                                                      user->Send(Protocol::PacketId::S_CHANGE_NICKNAME, res);
                                                  });
}

// =============================================================
// [12] 수동 클릭
// =============================================================

void ManualClickCommand::Execute(GameLogic& logic) {
    auto session = g_Server->GetSession(sessionId_);
    if (!session) return;

    auto user = logic.GetUserManager()->FindUser(session->GetPlayerId());
    if (!user) return;

    // EconomySystem에서 배치 처리
    auto result = logic.GetEconomySystem()->ProcessManualClickBatch(user, clickCount_);

    // 결과 패킷 전송
    Protocol::S_ManualClick res;
    res.set_success(result.success);
    res.set_earned_credits(result.earnedCredits);
    res.set_processed_clicks(result.processedClicks);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_MANUAL_CLICK, res);
}