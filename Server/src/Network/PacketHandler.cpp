#include "PacketHandler.h"

#include <iostream>

#include "../Game/GameLogic.h"
#include "../Network/Command.h"
#include "../Network/Server.h"
#include "../Persistence/PersistenceManager.h"
#include "../Utils/ChatFilter.h"

extern Server* g_Server;

// =============================================================
// 1. 패킷 분배기 (Switch-Case)
// =============================================================
void PacketHandler::HandlePacket(std::shared_ptr<ClientSession> session, uint16_t packetId, const char* buffer,
                                 uint16_t len) {
    // [안정성] 전체 패킷 처리를 try-catch로 보호
    try {
        // [검증] 버퍼 및 길이 유효성 체크
        if (len > 65535 || (len > 0 && !buffer)) {
            std::cerr << "[PacketHandler] Invalid packet: buffer=" << (void*)buffer << ", len=" << len
                      << ", packetId=" << packetId << std::endl;
            if (session) session->Disconnect();
            return;
        }
        // len == 0은 protobuf 기본값만 있는 유효한 패킷 (빈 body)
        static const char emptyBuf[1] = {0};
        const char* safeBuf = (buffer && len > 0) ? buffer : emptyBuf;
        uint16_t safeLen = len;

        switch (packetId) {
            // --- 인증 ---
            case Protocol::PacketId::C_LOGIN: {
                Protocol::C_Login pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleLoginReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_REGISTER: {
                Protocol::C_Register pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleRegisterReq(session, pkt);
                break;
            }

            // --- 게임 진입 ---
            case Protocol::PacketId::C_ENTER_GAME: {
                Protocol::C_EnterGame pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleEnterGameReq(session, pkt);
                break;
            }

            // --- 채팅 ---
            case Protocol::PacketId::C_CHAT: {
                Protocol::C_Chat pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleChatReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_WHISPER: {
                Protocol::C_Whisper pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleWhisperReq(session, pkt);
                break;
            }

            case Protocol::PacketId::C_UPGRADE_HARDWARE: {
                Protocol::C_UpgradeHardware pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleUpgradeHardwareReq(session, pkt);
                break;
            }

            // --- 룸 관리 ---
            case Protocol::PacketId::C_CREATE_ROOM: {
                Protocol::C_CreateRoom pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleCreateRoomReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_ROOM_LIST: {
                Protocol::C_RoomList pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleRoomListReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_ENTER_ROOM: {
                Protocol::C_EnterRoom pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleEnterRoomReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_LEAVE_ROOM: {
                Protocol::C_LeaveRoom pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleLeaveRoomReq(session, pkt);
                break;
            }

            // --- 크루(길드) 관리 ---
            case Protocol::PacketId::C_CREATE_CREW: {
                Protocol::C_CreateCrew pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleCreateCrewReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_CREW_LIST: {
                Protocol::C_CrewList pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleCrewListReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_JOIN_CREW_REQ: {
                Protocol::C_JoinCrewReq pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleJoinCrewReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_JOIN_CREW_ACCEPT: {
                Protocol::C_JoinCrewAccept pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleJoinCrewAcceptReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_CREW_MEMBER_LIST: {
                Protocol::C_CrewMemberList pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleCrewMemberListReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_KICK_CREW_MEMBER: {
                Protocol::C_KickCrewMember pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleKickCrewMemberReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_LEAVE_CREW: {
                Protocol::C_LeaveCrew pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleLeaveCrewReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_CREW_DONATE: {
                Protocol::C_CrewDonate pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleCrewDonateReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_CREW_INFO: {
                Protocol::C_CrewInfo pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleCrewInfoReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_CREW_RANKING: {
                Protocol::C_CrewRanking pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleCrewRankingReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_UPDATE_CREW_NOTICE: {
                Protocol::C_UpdateCrewNotice pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleUpdateCrewNoticeReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_CHANGE_CREW_ROLE: {
                Protocol::C_ChangeCrewRole pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleChangeCrewRoleReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_CREW_PENDING_LIST: {
                Protocol::C_CrewPendingList pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleCrewPendingListReq(session, pkt);
                break;
            }

            // --- 메가코프 ---
            case Protocol::PacketId::C_ENTER_MEGACORP: {
                Protocol::C_EnterMegaCorp pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleEnterMegaCorpReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_CLEAR_MEGACORP: {
                Protocol::C_ClearMegaCorp pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleClearMegaCorpReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_FAIL_MEGACORP: {
                Protocol::C_FailMegaCorp pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleFailMegaCorpReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_MEGACORP_INFO: {
                Protocol::C_MegaCorpInfo pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleMegaCorpInfoReq(session, pkt);
                break;
            }

            // --- 툴 ---
            case Protocol::PacketId::C_TOOL_LIST: {
                Protocol::C_ToolList pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleToolListReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_BUY_TOOL: {
                Protocol::C_BuyTool pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleBuyToolReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_EQUIP_TOOL: {
                Protocol::C_EquipTool pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleEquipToolReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_UNEQUIP_TOOL: {
                Protocol::C_UnequipTool pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleUnequipToolReq(session, pkt);
                break;
            }

            // --- 악명 (신분 세탁) ---
            case Protocol::PacketId::C_FORMAT: {
                Protocol::C_Format pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleFormatReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_BUY_SKILL: {
                Protocol::C_BuySkill pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleBuySkillReq(session, pkt);
                break;
            }

            // --- 일일 던전 ---
            case Protocol::PacketId::C_DAILY_DUNGEON_INFO: {
                Protocol::C_DailyDungeonInfo pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleDailyDungeonInfoReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_ENTER_DAILY_DUNGEON: {
                Protocol::C_EnterDailyDungeon pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleEnterDailyDungeonReq(session, pkt);
                break;
            }
            case Protocol::PacketId::C_CLEAR_DAILY_DUNGEON: {
                Protocol::C_ClearDailyDungeon pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleClearDailyDungeonReq(session, pkt);
                break;
            }

            // --- 월드 이벤트 ---
            case Protocol::PacketId::C_WORLD_EVENT_INFO: {
                Protocol::C_WorldEventInfo pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleWorldEventInfoReq(session, pkt);
                break;
            }

            // --- 업적 ---
            case Protocol::PacketId::C_ACHIEVEMENT_LIST: {
                Protocol::C_AchievementList pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleAchievementListReq(session, pkt);
                break;
            }

            // --- 수동 클릭 ---
            case Protocol::PacketId::C_MANUAL_CLICK: {
                Protocol::C_ManualClick pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleManualClickReq(session, pkt);
                break;
            }

            case Protocol::PacketId::C_CHANGE_NICKNAME: {
                Protocol::C_ChangeNickname pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleChangeNicknameReq(session, pkt);
                break;
            }

            case Protocol::PacketId::C_CHANGE_PROFILE_ICON: {
                Protocol::C_ChangeProfileIcon pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleChangeProfileIconReq(session, pkt);
                break;
            }

            // --- 리더보드 ---
            case Protocol::PacketId::C_LEADERBOARD: {
                Protocol::C_Leaderboard pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleLeaderboardReq(session, pkt);
                break;
            }

            // --- 튜토리얼 / 엔딩 ---
            case Protocol::PacketId::C_TUTORIAL_CLEAR: {
                Protocol::C_TutorialClear pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleTutorialClearReq(session, pkt);
                break;
            }

            case Protocol::PacketId::C_ENDING_REQ: {
                Protocol::C_EndingReq pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleEndingReq(session, pkt);
                break;
            }

            case Protocol::PacketId::C_DIALOG_CLEAR: {
                Protocol::C_DialogClear pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleDialogClearReq(session, pkt);
                break;
            }

            case Protocol::PacketId::C_CPS_BOOST_LIST: {
                Protocol::C_CpsBoostList pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleCpsBoostListReq(session, pkt);
                break;
            }

            case Protocol::PacketId::C_BUY_CPS_BOOST: {
                Protocol::C_BuyCpsBoost pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleBuyCpsBoostReq(session, pkt);
                break;
            }

            case Protocol::PacketId::C_DELETE_ACCOUNT: {
                Protocol::C_DeleteAccount pkt;
                if (pkt.ParseFromArray(safeBuf, safeLen)) HandleDeleteAccountReq(session, pkt);
                break;
            }

            default:
                break;
        }

    } catch (const std::exception& e) {
        // [안정성] 패킷 처리 중 예외 발생 시 서버 크래시 방지
        std::cerr << "[PacketHandler] Exception in HandlePacket: " << e.what() << " | PacketId: " << packetId
                  << " | Len: " << len << std::endl;

        // 해당 세션만 끊고 서버는 계속 실행
        if (session) {
            session->Disconnect();
        }
    } catch (...) {
        // [안정성] 알 수 없는 예외
        std::cerr << "[PacketHandler] Unknown exception in HandlePacket"
                  << " | PacketId: " << packetId << " | Len: " << len << std::endl;

        if (session) {
            session->Disconnect();
        }
    }
}

// =============================================================
// 3. 게임 로직 처리 (Command -> Queue)
// =============================================================

void PacketHandler::HandleLoginReq(std::shared_ptr<ClientSession> session, const Protocol::C_Login& pkt) {
    std::string authType = pkt.auth_type();
    std::string authKey = pkt.auth_key();

    // [Rate Limit] 로그인 시도: auth_key당 60초에 5회
    auto& rl = PersistenceManager::Instance().GetRateLimiter();
    if (!rl.AllowRequest("login", authKey, 5, 60)) {
        Protocol::S_Login res;
        res.set_success(false);
        res.set_player_uid(0);
        res.set_message("Too many login attempts. Try again later.");
        session->Send(Protocol::PacketId::S_LOGIN, res);
        return;
    }

    // DB 스레드에 로그인 요청
    PersistenceManager::Instance().TryLogin(
        authType, authKey, [session](int64_t userId, std::string nickname, int32_t crewId) {
            if (userId != -1) {
                // [성공] 메인 로직 큐에 LoginSuccessCommand 전달 (여기서 유저 생성 X)
                auto cmd = std::make_unique<LoginSuccessCommand>(session->GetSessionId(), userId, nickname, crewId);
                if (g_Server) {
                    g_Server->GetGLTInputQueue().Push(std::move(cmd));
                }
            } else {
                // [실패] 즉시 실패 응답 전송
                Protocol::S_Login res;
                res.set_success(false);
                res.set_player_uid(0);
                res.set_message("Account not found. Please Register.");

                session->Send(Protocol::PacketId::S_LOGIN, res);
            }
        });
}

void PacketHandler::HandleRegisterReq(std::shared_ptr<ClientSession> session, const Protocol::C_Register& pkt) {
    std::string authType = pkt.auth_type();
    std::string authKey = pkt.auth_key();
    std::string nickname = pkt.nickname();

    // [Rate Limit] 가입 시도: auth_key당 60초에 3회
    auto& rl = PersistenceManager::Instance().GetRateLimiter();
    if (!rl.AllowRequest("register", authKey, 3, 60)) {
        Protocol::S_Register res;
        res.set_success(false);
        res.set_message("Too many register attempts. Try again later.");
        session->Send(Protocol::PacketId::S_REGISTER, res);
        return;
    }

    // DB 스레드에 회원가입 요청
    PersistenceManager::Instance().RegisterUser(authType, authKey, nickname, [session](int64_t newId) {
        Protocol::S_Register res;
        if (newId == -1) {
            res.set_success(false);
            res.set_message("Registration Failed (Duplicate?)");
        } else if (newId == -2) {
            res.set_success(false);
            res.set_message("Registration Failed 닉네임은 2~12자 사이여야 합니다.");
        } else {
            res.set_success(true);
            res.set_message("Registration Complete");
        }
        session->Send(Protocol::PacketId::S_REGISTER, res);
    });
}

void PacketHandler::HandleEnterGameReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterGame& pkt) {
    uint64_t uid = session->GetPlayerId();
    if (uid == 0) return;  // 로그인 안 된 상태

    // 1. DB 스레드에 플레이어 데이터 로드 요청
    PersistenceManager::Instance().LoadPlayer(
        uid, [sessionId = session->GetSessionId()](bool success, PlayerData data) {
            if (success) {
                // 2. 로드 성공 시, 결과 처리를 위한 커맨드를 메인 큐에 넣음
                auto cmd = std::make_unique<EnterGameLoadedCommand>(sessionId, data);
                if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
            } else {
                // 로드 실패 처리 (로그 등)
                std::cerr << "[PacketHandler] LoadPlayer Failed for Session: " << sessionId << std::endl;
            }
        });
}
// 일반 채팅 (타입/타겟 포함)
void PacketHandler::HandleChatReq(std::shared_ptr<ClientSession> session, const Protocol::C_Chat& pkt) {
    if (session->GetPlayerId() == 0) return;

    // [Rate Limit] 채팅: 플레이어당 10초에 10회
    auto& rl = PersistenceManager::Instance().GetRateLimiter();
    if (!rl.AllowRequest("chat", std::to_string(session->GetPlayerId()), 10, 10)) {
        return;
    }

    // 채팅 길이 제한 (100자)
    if (pkt.message().size() > 100) return;

    std::string filtered = ChatFilter::Filter(pkt.message());
    if (filtered.empty()) return;

    auto cmd = std::make_unique<ChatCommand>(session->GetSessionId(), filtered, pkt.type(), pkt.target_uid());

    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 귓속말
void PacketHandler::HandleWhisperReq(std::shared_ptr<ClientSession> session, const Protocol::C_Whisper& pkt) {
    if (session->GetPlayerId() == 0) return;

    // [Rate Limit] 귓속말: 플레이어당 10초에 10회 (채팅과 동일 윈도우)
    auto& rl = PersistenceManager::Instance().GetRateLimiter();
    if (!rl.AllowRequest("chat", std::to_string(session->GetPlayerId()), 10, 10)) {
        return;
    }

    std::string filtered = ChatFilter::Filter(pkt.message());
    if (filtered.empty()) return;

    // 귓속말 커맨드 생성 (상대 닉네임, 메시지)
    auto cmd = std::make_unique<WhisperCommand>(session->GetSessionId(), pkt.target_nickname(), filtered);

    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// ... (CreateRoom, RoomList 등 룸 관련 코드는 기존 유지) ...
void PacketHandler::HandleCreateRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_CreateRoom& pkt) {
    if (session->GetPlayerId() == 0) return;

    // [Rate Limit] 방 생성: 플레이어당 60초에 3회
    auto& rl = PersistenceManager::Instance().GetRateLimiter();
    if (!rl.AllowRequest("room", std::to_string(session->GetPlayerId()), 3, 60)) {
        return;
    }

    auto cmd = std::make_unique<CreateRoomCommand>(session->GetSessionId(), pkt.title(), pkt.password());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleRoomListReq(std::shared_ptr<ClientSession> session, const Protocol::C_RoomList& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<RoomListCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleEnterRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterRoom& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<EnterRoomCommand>(session->GetSessionId(), pkt.room_id(), pkt.password());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleLeaveRoomReq(std::shared_ptr<ClientSession> session, const Protocol::C_LeaveRoom& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<LeaveRoomCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 1. 크루 생성
void PacketHandler::HandleCreateCrewReq(std::shared_ptr<ClientSession> session, const Protocol::C_CreateCrew& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<CreateCrewCommand>(session->GetSessionId(), pkt.name(), pkt.notice());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 2. 크루 목록 조회 (검색)
void PacketHandler::HandleCrewListReq(std::shared_ptr<ClientSession> session, const Protocol::C_CrewList& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<CrewListCommand>(session->GetSessionId(), pkt.search_keyword());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 3. 가입 신청 (유저 -> 서버)
void PacketHandler::HandleJoinCrewReq(std::shared_ptr<ClientSession> session, const Protocol::C_JoinCrewReq& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<JoinCrewReqCommand>(session->GetSessionId(), pkt.crew_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 4. 가입 승인/거절 (크루장 -> 서버)
void PacketHandler::HandleJoinCrewAcceptReq(std::shared_ptr<ClientSession> session,
                                            const Protocol::C_JoinCrewAccept& pkt) {
    if (session->GetPlayerId() == 0) return;
    // 대상 UID와 수락 여부(true/false) 전달
    auto cmd = std::make_unique<JoinCrewAcceptCommand>(session->GetSessionId(), pkt.target_uid(), pkt.is_accept());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 5. 멤버 목록 조회
void PacketHandler::HandleCrewMemberListReq(std::shared_ptr<ClientSession> session,
                                            const Protocol::C_CrewMemberList& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<CrewMemberListCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 6. 멤버 추방
void PacketHandler::HandleKickCrewMemberReq(std::shared_ptr<ClientSession> session,
                                            const Protocol::C_KickCrewMember& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<KickCrewMemberCommand>(session->GetSessionId(), pkt.target_uid());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 7. 크루 탈퇴
void PacketHandler::HandleLeaveCrewReq(std::shared_ptr<ClientSession> session, const Protocol::C_LeaveCrew& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<LeaveCrewCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 8. 크루 기부
void PacketHandler::HandleCrewDonateReq(std::shared_ptr<ClientSession> session, const Protocol::C_CrewDonate& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<CrewDonateCommand>(session->GetSessionId(), pkt.amount());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 9. 크루 상세 정보
void PacketHandler::HandleCrewInfoReq(std::shared_ptr<ClientSession> session, const Protocol::C_CrewInfo& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<CrewInfoCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 10. 크루 랭킹
void PacketHandler::HandleCrewRankingReq(std::shared_ptr<ClientSession> session, const Protocol::C_CrewRanking& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<CrewRankingCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 11. 크루 공지 수정
void PacketHandler::HandleUpdateCrewNoticeReq(std::shared_ptr<ClientSession> session,
                                              const Protocol::C_UpdateCrewNotice& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<UpdateCrewNoticeCommand>(session->GetSessionId(), pkt.notice());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// 12. 크루 역할 변경
void PacketHandler::HandleChangeCrewRoleReq(std::shared_ptr<ClientSession> session,
                                            const Protocol::C_ChangeCrewRole& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<ChangeCrewRoleCommand>(session->GetSessionId(), pkt.target_uid(),
                                                       static_cast<int32_t>(pkt.new_role()));
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleCrewPendingListReq(std::shared_ptr<ClientSession> session,
                                             const Protocol::C_CrewPendingList& pkt) {
    if (session->GetPlayerId() == 0) return;
    auto cmd = std::make_unique<CrewPendingListCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleUpgradeHardwareReq(std::shared_ptr<ClientSession> session,
                                             const Protocol::C_UpgradeHardware& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<UpgradeHardwareCommand>(session->GetSessionId(), pkt.hardware_type());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// =============================================================
// 메가코프 관련
// =============================================================

void PacketHandler::HandleEnterMegaCorpReq(std::shared_ptr<ClientSession> session,
                                           const Protocol::C_EnterMegaCorp& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<EnterMegaCorpCommand>(session->GetSessionId(), pkt.stage_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleClearMegaCorpReq(std::shared_ptr<ClientSession> session,
                                           const Protocol::C_ClearMegaCorp& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<ClearMegaCorpCommand>(session->GetSessionId(), pkt.stage_id(), pkt.damage_dealt());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleFailMegaCorpReq(std::shared_ptr<ClientSession> session, const Protocol::C_FailMegaCorp& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<FailMegaCorpCommand>(session->GetSessionId(), pkt.stage_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleMegaCorpInfoReq(std::shared_ptr<ClientSession> session, const Protocol::C_MegaCorpInfo& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<MegaCorpInfoCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// =============================================================
// 툴 관련
// =============================================================

void PacketHandler::HandleToolListReq(std::shared_ptr<ClientSession> session, const Protocol::C_ToolList& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<ToolListCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleBuyToolReq(std::shared_ptr<ClientSession> session, const Protocol::C_BuyTool& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<BuyToolCommand>(session->GetSessionId(), pkt.tool_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleEquipToolReq(std::shared_ptr<ClientSession> session, const Protocol::C_EquipTool& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<EquipToolCommand>(session->GetSessionId(), pkt.tool_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleUnequipToolReq(std::shared_ptr<ClientSession> session, const Protocol::C_UnequipTool& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<UnequipToolCommand>(session->GetSessionId(), pkt.tool_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// =============================================================
// 악명 (신분 세탁) 관련
// =============================================================

void PacketHandler::HandleFormatReq(std::shared_ptr<ClientSession> session, const Protocol::C_Format& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<FormatCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleBuySkillReq(std::shared_ptr<ClientSession> session, const Protocol::C_BuySkill& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<BuySkillCommand>(session->GetSessionId(), pkt.skill_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// =============================================================
// 일일 던전 관련
// =============================================================

void PacketHandler::HandleDailyDungeonInfoReq(std::shared_ptr<ClientSession> session,
                                              const Protocol::C_DailyDungeonInfo& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<DailyDungeonInfoCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleEnterDailyDungeonReq(std::shared_ptr<ClientSession> session,
                                               const Protocol::C_EnterDailyDungeon& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd =
        std::make_unique<EnterDailyDungeonCommand>(session->GetSessionId(), pkt.dungeon_type(), pkt.difficulty());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleClearDailyDungeonReq(std::shared_ptr<ClientSession> session,
                                               const Protocol::C_ClearDailyDungeon& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd =
        std::make_unique<ClearDailyDungeonCommand>(session->GetSessionId(), pkt.dungeon_type(), pkt.difficulty());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// =============================================================
// 월드 이벤트 관련
// =============================================================

void PacketHandler::HandleWorldEventInfoReq(std::shared_ptr<ClientSession> session,
                                            const Protocol::C_WorldEventInfo& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<WorldEventInfoCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// --- 업적 ---
void PacketHandler::HandleAchievementListReq(std::shared_ptr<ClientSession> session,
                                             const Protocol::C_AchievementList& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<AchievementListCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleChangeNicknameReq(std::shared_ptr<ClientSession> session,
                                            const Protocol::C_ChangeNickname& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<ChangeNicknameCommand>(session->GetSessionId(), pkt.new_nickname());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleChangeProfileIconReq(std::shared_ptr<ClientSession> session,
                                               const Protocol::C_ChangeProfileIcon& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<ChangeProfileIconCommand>(session->GetSessionId(), pkt.icon_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// =============================================================
// 수동 클릭 관련
// =============================================================

void PacketHandler::HandleManualClickReq(std::shared_ptr<ClientSession> session, const Protocol::C_ManualClick& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<ManualClickCommand>(session->GetSessionId(), pkt.click_count());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// =============================================================
// 리더보드 관련
// =============================================================

void PacketHandler::HandleLeaderboardReq(std::shared_ptr<ClientSession> session, const Protocol::C_Leaderboard& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<LeaderboardCommand>(session->GetSessionId(), pkt.type());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

// =============================================================
// 튜토리얼 / 엔딩 관련
// =============================================================

void PacketHandler::HandleTutorialClearReq(std::shared_ptr<ClientSession> session,
                                           const Protocol::C_TutorialClear& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<TutorialClearCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleDialogClearReq(std::shared_ptr<ClientSession> session, const Protocol::C_DialogClear& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<DialogClearCommand>(session->GetSessionId(), pkt.dialog_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleEndingReq(std::shared_ptr<ClientSession> session, const Protocol::C_EndingReq& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<EndingReqCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleCpsBoostListReq(std::shared_ptr<ClientSession> session, const Protocol::C_CpsBoostList& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<CpsBoostListCommand>(session->GetSessionId());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleBuyCpsBoostReq(std::shared_ptr<ClientSession> session, const Protocol::C_BuyCpsBoost& pkt) {
    if (session->GetPlayerId() == 0) return;

    auto cmd = std::make_unique<BuyCpsBoostCommand>(session->GetSessionId(), pkt.boost_id());
    if (g_Server) g_Server->GetGLTInputQueue().Push(std::move(cmd));
}

void PacketHandler::HandleDeleteAccountReq(std::shared_ptr<ClientSession> session,
                                           const Protocol::C_DeleteAccount& pkt) {
    std::string authType = pkt.auth_type();
    std::string authKey  = pkt.auth_key();

    if (authType.empty() || authKey.empty()) {
        Protocol::S_DeleteAccount res;
        res.set_success(false);
        res.set_message("Invalid request");
        session->Send(Protocol::PacketId::S_DELETE_ACCOUNT, res);
        return;
    }

    // Rate limit: auth_key당 60초에 3회
    auto& rl = PersistenceManager::Instance().GetRateLimiter();
    if (!rl.AllowRequest("delete_account", authKey, 3, 60)) {
        Protocol::S_DeleteAccount res;
        res.set_success(false);
        res.set_message("Too many attempts. Try again later.");
        session->Send(Protocol::PacketId::S_DELETE_ACCOUNT, res);
        return;
    }

    PersistenceManager::Instance().DeleteAccount(
        authType, authKey, [session](bool ok, int64_t /*userId*/) {
            Protocol::S_DeleteAccount res;
            res.set_success(ok);
            res.set_message(ok ? "Account deleted" : "Account not found");
            session->Send(Protocol::PacketId::S_DELETE_ACCOUNT, res);
            // Disconnect은 클라이언트가 응답 수신 후 처리 (서버에서 즉시 끊으면 Send 버퍼가 flush되기 전에 소켓이 닫힘)
        });
}