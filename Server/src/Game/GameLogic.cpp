#include "GameLogic.h"

#include <algorithm>
#include <chrono>
#include <iostream>

#include "../Logging/LogManager.h"
#include "../Network/Command.h"
#include "../Network/Server.h"
#include "../Persistence/PersistenceManager.h"
#include "DataManager.h"
#include "Object/CrewManager.h"
#include "Object/RoomManager.h"
#include "Object/UserManager.h"
#include "Systems/AchievementSystem.h"
#include "Systems/DailyDungeonSystem.h"
#include "Systems/EconomySystem.h"
#include "Systems/GrowthSystem.h"
#include "Systems/InfamySystem.h"
#include "Systems/LeaderboardManager.h"
#include "Systems/LevelSystem.h"
#include "Systems/MegaCorpSystem.h"
#include "Systems/SocialSystem.h"
#include "Systems/WorldEventSystem.h"

extern Server* g_Server;

GameLogic::GameLogic(ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue) : inputQueue_(inputQueue) {
    // 1. 매니저 생성
    userManager_ = std::make_unique<UserManager>();
    crewManager_ = std::make_unique<CrewManager>();

    // 2. 시스템 생성 (주의: LevelSystem을 먼저 생성 후 EconomySystem에 전달)
    levelSystem_ = std::make_unique<LevelSystem>();
    economySystem_ = std::make_unique<EconomySystem>(levelSystem_.get());
    growthSystem_ = std::make_unique<GrowthSystem>();
    socialSystem_ = std::make_unique<SocialSystem>();
    megaCorpSystem_ = std::make_unique<MegaCorpSystem>();
    infamySystem_ = std::make_unique<InfamySystem>();
    dailyDungeonSystem_ = std::make_unique<DailyDungeonSystem>();
    worldEventSystem_ = std::make_unique<WorldEventSystem>();
    achievementSystem_ = std::make_unique<AchievementSystem>();
    leaderboardManager_ = std::make_unique<LeaderboardManager>();

    // 3. 시스템 간 연결 설정
    megaCorpSystem_->SetEconomySystem(economySystem_.get());
    megaCorpSystem_->SetSocialSystem(socialSystem_.get());
    economySystem_->SetWorldEventSystem(worldEventSystem_.get());
    growthSystem_->SetEconomySystem(economySystem_.get());
    levelSystem_->SetEconomySystem(economySystem_.get());
    dailyDungeonSystem_->SetEconomySystem(economySystem_.get());
    achievementSystem_->SetEconomySystem(economySystem_.get());
    infamySystem_->SetEconomySystem(economySystem_.get());

    // 리더보드 매니저 연결
    levelSystem_->SetLeaderboardManager(leaderboardManager_.get());
    economySystem_->SetLeaderboardManager(leaderboardManager_.get());
    infamySystem_->SetLeaderboardManager(leaderboardManager_.get());

    // CrewManager 연결
    levelSystem_->SetCrewManager(crewManager_.get());
}

GameLogic::~GameLogic() {
    Stop();
}

void GameLogic::Stop() {
    running_ = false;
}

void GameLogic::Initialize() {
    DataManager::Instance().Initialize();
    roomManager_ = std::make_unique<RoomManager>();
    roomManager_->Initialize();
    crewManager_->Initialize();

    // 리더보드: Redis 연결
    leaderboardManager_->Initialize(&PersistenceManager::Instance().GetRedisClient());
}

void GameLogic::Run() {
    running_ = true;

    using clock = std::chrono::steady_clock;
    using ms = std::chrono::milliseconds;
    using fsec = std::chrono::duration<float>;

    auto lastTime = clock::now();

    while (running_) {
        auto now = clock::now();
        float dt = std::chrono::duration_cast<fsec>(now - lastTime).count();
        lastTime = now;

        // -------------------------------------------------------
        // [Command] 배치 처리 - 한 번에 최대 200개
        // -------------------------------------------------------
        std::unique_ptr<ICommand> cmd;
        int processed = 0;
        while (processed < 200 && inputQueue_.Pop(cmd)) {
            if (cmd) cmd->Execute(*this);
            ++processed;
        }
        if (processed == 0) {
            std::this_thread::sleep_for(ms(1));
        }

        // -------------------------------------------------------
        // [Update] 시스템 로직
        // -------------------------------------------------------

        // 경제 시스템: 5초마다 CPS 틱 지급 + S_UPDATE_GOODS + DB 저장
        if (economySystem_) {
            economySystem_->Update(dt, *userManager_);
        }

        // 월드 이벤트: 이벤트 스케줄링 및 만료 체크
        if (worldEventSystem_) {
            worldEventSystem_->Update(dt, *userManager_);
        }
    }
}

// =============================================================
// [1] 인증/접속 관련
// =============================================================

void GameLogic::ProcessLoginSuccess(uint32_t sessionId, uint64_t playerId, const std::string& nickname,
                                    int32_t crewId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    // 이미 접속 중인지 확인 (Reject 정책)
    auto existingUser = userManager_->FindUser(playerId);
    if (existingUser != nullptr) {
        Protocol::S_Login res;
        res.set_success(false);
        res.set_player_uid(0);
        res.set_message("이미 접속 중인 계정입니다.");
        session->Send(Protocol::PacketId::S_LOGIN, res);
        return;
    }

    // 세션 정보 갱신
    session->SetPlayerId(playerId);
    session->SetNickname(nickname);

    // User 객체 생성
    auto newUser = std::make_shared<User>(playerId, nickname, session);
    if (crewId != 0) {
        newUser->SetCrewId(crewId);
    }

    // UserManager에 등록
    userManager_->AddUser(newUser);

    // 성공 패킷 전송
    Protocol::S_Login res;
    res.set_success(true);
    res.set_player_uid(playerId);
    res.set_message("Login Success");
    newUser->Send(Protocol::PacketId::S_LOGIN, res);
}

void GameLogic::ProcessLogout(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    uint64_t playerId = 0;

    if (session) {
        playerId = session->GetPlayerId();
    }

    if (playerId != 0) {
        // 로그아웃 시간 저장
        int64_t logoutTime =
            std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
                .count();
        PersistenceManager::Instance().SaveLastLogoutTime(playerId, logoutTime);

        // 방 나가기 처리
        int32_t roomId = session->GetRoomId();
        if (roomId != 0) {
            auto room = roomManager_->GetRoom(roomId);
            if (room) room->Leave(sessionId);
        }

        // UserManager에서 제거
        userManager_->RemoveUser(playerId);
    }
}

void GameLogic::ProcessEnterGameLoaded(uint32_t sessionId, const PlayerData& data) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    // 이미 게임에 진입한 유저는 중복 처리 방지
    if (user->IsGameEntered()) {
        std::cout << "[EnterGame] 중복 진입 요청 무시: " << user->GetPlayerId() << std::endl;
        return;
    }
    user->SetGameEntered(true);

    // 유저 객체에 DB 데이터 반영
    if (!data.nickname.empty()) {
        user->SetNickname(data.nickname);
        session->SetNickname(data.nickname);
    }
    user->SetCredits(data.credits);
    user->SetCpuLevel(data.hardware.cpuLevel);
    user->SetRamLevel(data.hardware.ramLevel);
    user->SetNetworkLevel(data.hardware.networkLevel);
    user->SetLevel(data.level);
    user->SetExp(data.exp);
    user->SetDia(data.dia);
    user->SetCrewId(data.crewId);
    if (data.crewId != 0) {
        auto crew = crewManager_->GetCrew(data.crewId);
        if (crew) {
            auto buffs = crew->CalculateBuffs();
            user->SetCrewBuffs(buffs.cps_bonus(), buffs.credit_bonus());
        }
    }

    // CPS 계산 시각 초기화
    if (data.lastCpsCalcTime == 0) {
        auto now = std::chrono::system_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        user->SetLastCpsCalcTime(ms);
        PersistenceManager::Instance().SaveUserCreditsAndTime(user->GetPlayerId(), user->GetCredits(), ms);
    } else {
        user->SetLastCpsCalcTime(data.lastCpsCalcTime);
    }

    // 메가코프 데이터 반영
    user->SetCurrentStageId(data.megaCorp.currentStageId);
    user->SetMaxClearedId(data.megaCorp.maxClearedId);
    user->SetMegaCorpEntryTime(data.megaCorp.entryTime);
    user->SetTotalCreditPerSec(data.megaCorp.totalCreditPerSec);
    user->SetLastRewardTime(data.megaCorp.lastRewardTime);

    // 툴 데이터 반영
    for (int toolId : data.ownedTools) {
        user->AddOwnedTool(toolId);
    }
    for (int toolId : data.equippedTools) {
        user->AddOwnedTool(toolId);
        user->EquipTool(toolId);
    }

    // 악명 데이터 반영
    user->SetInfamyLevel(data.infamyLevel);
    user->SetInfamyPoints(data.infamyPoints);
    for (int skillId : data.skills) {
        user->AddSkill(skillId);
    }

    // 일일 던전 데이터 반영
    user->SetDailyCreditClears(data.dailyDungeon.creditClearCount);
    user->SetDailyToolClears(data.dailyDungeon.toolClearCount);
    user->SetLastDungeonDate(data.dailyDungeon.lastClearDate);

    // 업적 데이터 반영
    for (int achId : data.completedAchievements) {
        user->AddCompletedAchievement(achId);
    }
    for (auto& [key, val] : data.counters) {
        user->SetCounter(key, val);
    }

    // 프로필 데이터 반영
    user->SetIconId(data.iconId);

    // 리더보드 초기 동기화 (Redis ZAdd 3회 → 워커 스레드로 오프로드)
    if (leaderboardManager_) {
        auto pid = user->GetPlayerId();
        auto nick = user->GetNickname();
        auto level = user->GetLevel();
        auto exp = user->GetExp();
        auto credits = user->GetCredits();
        auto infamyLevel = user->GetInfamyLevel();
        auto infamyPoints = user->GetInfamyPoints();
        auto lm = leaderboardManager_.get();
        PersistenceManager::Instance().PushAsyncTask([lm, pid, nick, level, exp, credits, infamyLevel, infamyPoints]() {
            lm->UpdateLevel(pid, nick, level, exp);
            lm->UpdateCredits(pid, nick, credits);
            lm->UpdateInfamy(pid, nick, infamyLevel, infamyPoints);
        });
    }

    // 오프라인 보상 계산에 필요한 lastLogoutTime 설정 (Send 전에 반영)
    user->SetLastLogoutTime(data.lastLogoutTime);

    // 응답 패킷 생성 및 즉시 전송 (클라이언트 대기 해제)
    {
        Protocol::S_PlayerInfo res;
        res.set_player_uid(user->GetPlayerId());
        res.set_nickname(user->GetNickname());
        res.set_credits(user->GetCredits());
        res.set_dia(user->GetDia());
        res.set_level(user->GetLevel());
        res.set_exp(user->GetExp());
        res.set_cpu_level(user->GetCpuLevel());
        res.set_ram_level(user->GetRamLevel());
        res.set_network_level(user->GetNetworkLevel());
        res.set_crew_id(user->GetCrewId());

        if (user->GetCrewId() > 0) {
            auto crew = crewManager_->GetCrew(user->GetCrewId());
            if (crew) {
                res.set_crew_name(crew->GetName());
                res.set_crew_role(crew->GetMemberRole(user->GetPlayerId()));
            }
        }

        for (int toolId : user->GetOwnedTools()) {
            res.add_owned_tools(toolId);
        }
        for (int toolId : user->GetEquippedTools()) {
            res.add_equipped_tools(toolId);
        }

        res.set_threat_level(user->CalculateThreatLevel());
        res.set_infamy_level(user->GetInfamyLevel());
        res.set_infamy_points(user->GetInfamyPoints());
        for (int skillId : user->GetSkills()) {
            res.add_skills(skillId);
        }
        res.set_icon_id(user->GetIconId());

        for (const auto& [id, dlg] : DataManager::Instance().GetAllDialogs()) {
            auto* flag = res.add_dialog_unlock_flag();
            flag->set_dialog_id(id);
            flag->set_unlocked(user->IsDialogUnlocked(id));
        }

        user->Send(Protocol::PacketId::S_PLAYER_INFO, res);
    }

    // 로그인 카운터 증가 + 업적 체크 (S_PLAYER_INFO 이후, 별도 패킷으로 전송됨)
    user->AddCounter("LOGIN_COUNT", 1);
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "LOGIN_COUNT", user->GetCounter("LOGIN_COUNT"));
    if (achievementSystem_) {
        achievementSystem_->OnEvent(user, "ON_LOGIN");
    }

    // 오프라인 보상 처리 (S_PLAYER_INFO 이후, 별도 패킷으로 전송됨)
    if (economySystem_) {
        auto offlineResult = economySystem_->ProcessOfflineReward(user);
        if (offlineResult.hasReward) {
            Protocol::S_OfflineReward offlinePkt;
            offlinePkt.set_offline_seconds(offlineResult.offlineSeconds);
            offlinePkt.set_earned_credits(offlineResult.earnedCredits);
            offlinePkt.set_cps_used(offlineResult.cpsUsed);
            offlinePkt.set_efficiency(offlineResult.efficiency);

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
    }
}

// =============================================================
// [2] 채팅 관련
// =============================================================

void GameLogic::ProcessChat(uint32_t sessionId, const std::string& message, Protocol::ChatType type,
                            uint64_t /*targetUid*/) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    // 디버그 명령어: /gainexp <amount>
    if (message.rfind("/gainexp ", 0) == 0) {
        try {
            int64_t expAmount = std::stoll(message.substr(9));
            if (expAmount > 0) {
                levelSystem_->GainExp(user, expAmount);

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
    res.set_message(message);
    res.set_type(type);
    res.set_infamy_level(user->GetInfamyLevel());

    switch (type) {
        case Protocol::ChatType::CHAT_TYPE_NORMAL: {
            int32_t roomId = user->GetRoomId();
            auto room = roomManager_->GetRoom(roomId);
            if (room) room->Broadcast(Protocol::PacketId::S_CHAT, res);
            break;
        }
        case Protocol::ChatType::CHAT_TYPE_CREW: {
            int32_t crewId = user->GetCrewId();
            if (crewId == 0) return;
            auto crew = crewManager_->GetCrew(crewId);
            if (crew) {
                crew->Broadcast(Protocol::PacketId::S_CHAT, res, userManager_.get());
            }
            break;
        }
        case Protocol::ChatType::CHAT_TYPE_GLOBAL: {
            userManager_->Broadcast(Protocol::PacketId::S_CHAT, res);
            break;
        }
        default:
            break;
    }

    // 업적: 채팅 카운터
    user->AddCounter("TOTAL_CHATS", 1);
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "TOTAL_CHATS", user->GetCounter("TOTAL_CHATS"));
    if (achievementSystem_) {
        achievementSystem_->OnEvent(user, "ON_CHAT");
    }
}

void GameLogic::ProcessWhisper(uint32_t sessionId, const std::string& targetNick, const std::string& message) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto myUser = userManager_->FindUser(session->GetPlayerId());
    if (!myUser) return;

    auto targetUser = userManager_->FindUserByNickname(targetNick);
    if (targetUser) {
        Protocol::S_Whisper pktToTarget;
        pktToTarget.set_is_send(false);
        pktToTarget.set_other_uid(myUser->GetPlayerId());
        pktToTarget.set_other_nickname(myUser->GetNickname());
        pktToTarget.set_message(message);
        targetUser->Send(Protocol::PacketId::S_WHISPER, pktToTarget);

        Protocol::S_Whisper pktToMe;
        pktToMe.set_is_send(true);
        pktToMe.set_other_uid(targetUser->GetPlayerId());
        pktToMe.set_other_nickname(targetUser->GetNickname());
        pktToMe.set_message(message);
        myUser->Send(Protocol::PacketId::S_WHISPER, pktToMe);
    } else {
        Protocol::S_Chat sysMsg;
        sysMsg.set_message("현재 접속 중인 유저가 아닙니다.");
        sysMsg.set_type(Protocol::ChatType::CHAT_TYPE_SYSTEM);
        myUser->Send(Protocol::PacketId::S_CHAT, sysMsg);
    }
}

// =============================================================
// [3] 룸 관련
// =============================================================

void GameLogic::ProcessEnterRoom(uint32_t sessionId, int32_t roomId, const std::string& password) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    int32_t currentRoomId = session->GetRoomId();
    int32_t targetRoomId = roomId;

    if (currentRoomId == targetRoomId) {
        return;
    }

    auto newRoom = roomManager_->GetRoom(targetRoomId);
    if (!newRoom) {
        Protocol::S_EnterRoom res;
        res.set_success(false);
        session->Send(Protocol::PacketId::S_ENTER_ROOM, res);
        return;
    }

    if (!newRoom->Enter(session, password)) {
        Protocol::S_EnterRoom res;
        res.set_success(false);
        session->Send(Protocol::PacketId::S_ENTER_ROOM, res);
        return;
    }

    if (currentRoomId != 0) {
        auto oldRoom = roomManager_->GetRoom(currentRoomId);
        if (oldRoom) oldRoom->Leave(sessionId);
    }

    session->SetRoomId(targetRoomId);

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (user) user->SetRoomId(targetRoomId);

    Protocol::S_EnterRoom res;
    res.set_success(true);
    res.set_room_id(targetRoomId);
    session->Send(Protocol::PacketId::S_ENTER_ROOM, res);
}

void GameLogic::ProcessLeaveRoom(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    int32_t currentRoomId = session->GetRoomId();
    if (currentRoomId == 0) return;

    auto room = roomManager_->GetRoom(currentRoomId);
    if (room) {
        room->Leave(sessionId);
        if (room->GetUserCount() <= 0) {
            roomManager_->DeleteRoom(currentRoomId);
        }
    }
    session->SetRoomId(0);

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (user) user->SetRoomId(0);

    Protocol::S_LeaveRoom res;
    res.set_success(true);
    res.set_prev_room_id(currentRoomId);
    session->Send(Protocol::PacketId::S_LEAVE_ROOM, res);
}

void GameLogic::ProcessCreateRoom(uint32_t sessionId, const std::string& title, const std::string& password,
                                  int32_t max_user_count) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    int32_t newRoomId = roomManager_->CreateRoom(title, password, max_user_count);

    Protocol::S_CreateRoom res;
    res.set_success(true);
    res.set_room_id(newRoomId);
    res.set_title(title);
    session->Send(Protocol::PacketId::S_CREATE_ROOM, res);
}

void GameLogic::ProcessRoomList(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    Protocol::S_RoomList res = roomManager_->GetRoomListPacket();
    session->Send(Protocol::PacketId::S_ROOM_LIST, res);
}

// =============================================================
// [4] 크루 관련
// =============================================================

void GameLogic::ProcessCreateCrew(uint32_t sessionId, const std::string& name, const std::string& notice) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (user->GetCrewId() != 0) {
        Protocol::S_CreateCrew res;
        res.set_success(false);
        res.set_message("이미 가입된 크루가 있습니다.");
        user->Send(Protocol::PacketId::S_CREATE_CREW, res);
        return;
    }

    if (user->GetLevel() < 10) {
        Protocol::S_CreateCrew res;
        res.set_success(false);
        res.set_message("크루 생성은 레벨 10 이상부터 가능합니다.");
        user->Send(Protocol::PacketId::S_CREATE_CREW, res);
        return;
    }

    if (!economySystem_->SpendMoney(user, 10000)) {
        Protocol::S_CreateCrew res;
        res.set_success(false);
        res.set_message("크루 생성에 10,000 크레딧이 필요합니다.");
        user->Send(Protocol::PacketId::S_CREATE_CREW, res);
        return;
    }

    crewManager_->CreateCrew(name, user->GetPlayerId(), notice, sessionId, userManager_.get());
}

void GameLogic::ProcessCrewList(uint32_t sessionId, const std::string& keyword) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_CrewList res;
    auto allCrews = crewManager_->GetAllCrews();

    for (const auto& crew : allCrews) {
        if (keyword.empty() || crew->GetName().find(keyword) != std::string::npos) {
            auto* crewInfo = res.add_crews();
            crewInfo->set_crew_id(crew->GetCrewId());
            crewInfo->set_name(crew->GetName());

            crewInfo->set_master_name(crew->GetLeaderName());
            crewInfo->set_member_count(crew->GetMemberCount());
            crewInfo->set_max_member_count(crew->GetMaxMemberCount());
            crewInfo->set_notice(crew->GetNotice());
        }
    }

    user->Send(Protocol::PacketId::S_CREW_LIST, res);
}

void GameLogic::ProcessJoinCrewReq(uint32_t sessionId, int32_t crewId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_JoinCrewReq res;
    auto crew = crewManager_->GetCrew(crewId);
    if (!crew) {
        res.set_success(false);
        res.set_message("존재하지 않는 크루입니다.");
        user->Send(Protocol::PacketId::S_JOIN_CREW_REQ, res);
        return;
    }

    if (user->GetCrewId() != 0) {
        res.set_success(false);
        res.set_message("이미 크루에 소속되어 있습니다.");
        user->Send(Protocol::PacketId::S_JOIN_CREW_REQ, res);
        return;
    }

    if (crew->IsMember(user->GetPlayerId())) {
        res.set_success(false);
        res.set_message("이미 해당 크루의 멤버입니다.");
        user->Send(Protocol::PacketId::S_JOIN_CREW_REQ, res);
        return;
    }

    if (!crew->AddPendingRequest(user->GetPlayerId(), user->GetNickname(), user->GetLevel(), user->GetInfamyLevel())) {
        res.set_success(false);
        res.set_message("이미 가입 신청 중입니다.");
        user->Send(Protocol::PacketId::S_JOIN_CREW_REQ, res);
        return;
    }

    PersistenceManager::Instance().AddCrewPendingRequest(crewId, user->GetPlayerId());

    res.set_success(true);
    res.set_message("가입 신청을 보냈습니다. (길드장의 승인을 기다리세요)");
    user->Send(Protocol::PacketId::S_JOIN_CREW_REQ, res);

    // 크루장에게 알림
    auto leader = userManager_->FindUser(crew->GetLeaderId());
    if (leader) {
        Protocol::S_Notice notice;
        notice.set_notice_text("[크루] " + user->GetNickname() + "님이 가입을 신청했습니다.");
        notice.set_notice_type(3);  // 3 = Crew Notice
        leader->Send(Protocol::PacketId::S_NOTICE, notice);
    }
}

void GameLogic::ProcessJoinCrewAccept(uint32_t sessionId, uint64_t targetUid, bool isAccept) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto masterUser = userManager_->FindUser(session->GetPlayerId());
    if (!masterUser) return;

    int32_t crewId = masterUser->GetCrewId();
    auto crew = crewManager_->GetCrew(crewId);
    if (!crew) return;

    if (!crew->IsLeaderOrSubMaster(masterUser->GetPlayerId())) {
        Protocol::S_JoinCrewAccept res;
        res.set_success(false);
        res.set_is_accept(false);
        res.set_target_nickname("");
        masterUser->Send(Protocol::PacketId::S_JOIN_CREW_ACCEPT, res);
        return;
    }

    // pending 목록에 없으면 거부
    if (!crew->HasPendingRequest(targetUid)) {
        Protocol::S_JoinCrewAccept res;
        res.set_success(false);
        res.set_is_accept(false);
        res.set_target_nickname("");
        masterUser->Send(Protocol::PacketId::S_JOIN_CREW_ACCEPT, res);
        return;
    }

    // pending에서 제거 (메모리 + DB)
    crew->RemovePendingRequest(targetUid);
    PersistenceManager::Instance().RemoveCrewPendingRequest(crewId, targetUid);

    if (isAccept) {
        if (crew->GetMemberCount() >= crew->GetMaxMemberCount()) {
            Protocol::S_JoinCrewAccept res;
            res.set_success(false);
            res.set_is_accept(false);
            res.set_target_nickname("");
            masterUser->Send(Protocol::PacketId::S_JOIN_CREW_ACCEPT, res);
            return;
        }

        // PendingInfo에서 캐시 정보 가져오기
        auto pendingInfo = crew->GetMemberInfo(targetUid);  // 없으면 빈 값
        // PendingRequests에 저장된 정보 활용
        auto pendingList = crew->GetPendingRequests();
        std::string cachedNick;
        int32_t cachedLevel = 0;
        int32_t cachedInfamy = 0;
        for (const auto& p : pendingList) {
            if (p.playerId == targetUid) {
                cachedNick = p.nickname;
                cachedLevel = p.level;
                cachedInfamy = p.infamyLevel;
                break;
            }
        }

        // 온라인이면 최신 정보 사용
        auto targetUser = userManager_->FindUser(targetUid);
        std::string targetNickname = cachedNick.empty() ? "Unknown" : cachedNick;
        int32_t targetLevel = cachedLevel;
        int32_t targetInfamy = cachedInfamy;
        if (targetUser) {
            targetNickname = targetUser->GetNickname();
            targetLevel = targetUser->GetLevel();
            targetInfamy = targetUser->GetInfamyLevel();
        }

        // 크루 가입 처리 (오프라인이어도 수행)
        crew->AddMember(targetUid, Protocol::ROLE_MEMBER, targetNickname, targetLevel, targetInfamy);
        PersistenceManager::Instance().UpdateUserCrewId(targetUid, crewId);

        if (targetUser) {
            targetUser->SetCrewId(crewId);
            auto buffs = crew->CalculateBuffs();
            targetUser->SetCrewBuffs(buffs.cps_bonus(), buffs.credit_bonus());

            Protocol::S_Notice notice;
            notice.set_notice_text("[크루] " + crew->GetName() + " 크루에 가입되었습니다!");
            notice.set_notice_type(3);
            targetUser->Send(Protocol::PacketId::S_NOTICE, notice);

            if (achievementSystem_) {
                achievementSystem_->OnEvent(targetUser, "ON_CREW_JOIN");
            }
        }

        Protocol::S_JoinCrewAccept res;
        res.set_success(true);
        res.set_is_accept(true);
        res.set_target_nickname(targetNickname);
        masterUser->Send(Protocol::PacketId::S_JOIN_CREW_ACCEPT, res);
    } else {
        // 거절 시 신청자에게 알림 (온라인이면)
        auto targetUser = userManager_->FindUser(targetUid);
        if (targetUser) {
            Protocol::S_Notice notice;
            notice.set_notice_text("[크루] " + crew->GetName() + " 크루 가입이 거절되었습니다.");
            notice.set_notice_type(3);
            targetUser->Send(Protocol::PacketId::S_NOTICE, notice);
        }

        Protocol::S_JoinCrewAccept res;
        res.set_success(true);
        res.set_is_accept(false);
        res.set_target_nickname(targetUser ? targetUser->GetNickname() : "");
        masterUser->Send(Protocol::PacketId::S_JOIN_CREW_ACCEPT, res);
    }
}

void GameLogic::ProcessCrewMemberList(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user || user->GetCrewId() == 0) return;

    auto crew = crewManager_->GetCrew(user->GetCrewId());
    if (!crew) return;

    Protocol::S_CrewMemberList res;
    res.set_crew_id(crew->GetCrewId());

    auto memberIds = crew->GetMemberIds();
    for (uint64_t memberId : memberIds) {
        auto* memberProto = res.add_members();
        memberProto->set_player_uid(memberId);
        memberProto->set_role(crew->GetMemberRole(memberId));

        // 캐시에서 기본 정보 가져오기
        auto cached = crew->GetMemberInfo(memberId);
        memberProto->set_infamy_level(cached.infamyLevel);

        // 온라인이면 최신 정보 사용, 오프라인이면 캐시 사용
        auto memberUser = userManager_->FindUser(memberId);
        if (memberUser) {
            memberProto->set_nickname(memberUser->GetNickname());
            memberProto->set_is_online(true);
            memberProto->set_level(memberUser->GetLevel());
            memberProto->set_infamy_level(memberUser->GetInfamyLevel());
        } else {
            memberProto->set_nickname(cached.nickname);
            memberProto->set_is_online(false);
            memberProto->set_level(cached.level);
        }
    }

    user->Send(Protocol::PacketId::S_CREW_MEMBER_LIST, res);
}

void GameLogic::ProcessKickCrewMember(uint32_t sessionId, uint64_t targetUid) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto masterUser = userManager_->FindUser(session->GetPlayerId());
    if (!masterUser) return;

    auto crew = crewManager_->GetCrew(masterUser->GetCrewId());
    if (!crew) return;

    if (!crew->IsLeaderOrSubMaster(masterUser->GetPlayerId())) {
        Protocol::S_KickCrewMember res;
        res.set_success(false);
        res.set_target_uid(targetUid);
        res.set_message("추방 권한이 없습니다.");
        masterUser->Send(Protocol::PacketId::S_KICK_CREW_MEMBER, res);
        return;
    }

    if (targetUid == masterUser->GetPlayerId()) {
        Protocol::S_KickCrewMember res;
        res.set_success(false);
        res.set_target_uid(targetUid);
        masterUser->Send(Protocol::PacketId::S_KICK_CREW_MEMBER, res);
        return;
    }

    crew->RemoveMember(targetUid);
    auto targetUser = userManager_->FindUser(targetUid);
    if (targetUser) {
        targetUser->SetCrewId(0);
        targetUser->ClearCrewBuffs();
    }
    PersistenceManager::Instance().RemoveCrewMember(targetUid);

    Protocol::S_KickCrewMember res;
    res.set_success(true);
    res.set_target_uid(targetUid);
    masterUser->Send(Protocol::PacketId::S_KICK_CREW_MEMBER, res);
}

void GameLogic::ProcessLeaveCrew(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user || user->GetCrewId() == 0) return;

    int32_t crewId = user->GetCrewId();
    auto crew = crewManager_->GetCrew(crewId);
    if (!crew) return;

    uint64_t playerId = user->GetPlayerId();
    bool isLeader = (crew->GetLeaderId() == playerId);

    // 리더 탈퇴 처리
    if (isLeader) {
        auto memberIds = crew->GetMemberIds();

        // 혼자 남은 경우: 크루 해산
        if (memberIds.size() <= 1) {
            crew->RemoveMember(playerId);
            user->SetCrewId(0);
            PersistenceManager::Instance().RemoveCrewMember(playerId);
            PersistenceManager::Instance().RemoveAllCrewPendingRequests(crewId);
            crewManager_->RemoveCrew(crewId);

            Protocol::S_LeaveCrew res;
            res.set_success(true);
            res.set_message("크루가 해산되었습니다.");
            user->Send(Protocol::PacketId::S_LEAVE_CREW, res);
            return;
        }

        // 자동 위임: 부리더 우선, 없으면 일반 멤버
        uint64_t newLeaderId = 0;

        // 1) 부리더 찾기
        for (uint64_t memberId : memberIds) {
            if (memberId == playerId) continue;
            if (crew->GetMemberRole(memberId) == Protocol::ROLE_SUB_MASTER) {
                newLeaderId = memberId;
                break;
            }
        }

        // 2) 부리더 없으면 아무 멤버
        if (newLeaderId == 0) {
            for (uint64_t memberId : memberIds) {
                if (memberId == playerId) continue;
                newLeaderId = memberId;
                break;
            }
        }

        // 리더 위임
        crew->SetLeaderId(newLeaderId);
        crew->SetMemberRole(newLeaderId, Protocol::ROLE_MASTER);
        PersistenceManager::Instance().UpdateCrewLeader(crewId, newLeaderId);
        PersistenceManager::Instance().UpdateUserCrewRole(newLeaderId, Protocol::ROLE_MASTER);

        // 새 리더 이름 캐시 갱신
        auto newLeaderUser = userManager_->FindUser(newLeaderId);
        if (newLeaderUser) {
            crew->SetLeaderName(newLeaderUser->GetNickname());
        }

        // 새 리더에게 알림
        if (newLeaderUser) {
            Protocol::S_Notice notice;
            notice.set_notice_text("크루장이 탈퇴하여 당신이 새로운 크루장이 되었습니다.");
            newLeaderUser->Send(Protocol::PacketId::S_NOTICE, notice);
        }
    }

    // 공통: 탈퇴 처리
    crew->RemoveMember(playerId);
    user->SetCrewId(0);
    user->ClearCrewBuffs();
    PersistenceManager::Instance().RemoveCrewMember(playerId);

    Protocol::S_LeaveCrew res;
    res.set_success(true);
    res.set_message("크루에서 탈퇴하였습니다.");
    user->Send(Protocol::PacketId::S_LEAVE_CREW, res);
}

void GameLogic::ProcessCrewDonate(uint32_t sessionId, int64_t amount) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_CrewDonate res;
    int32_t crewId = user->GetCrewId();
    if (crewId == 0) {
        res.set_success(false);
        res.set_message("소속된 크루가 없습니다.");
        user->Send(Protocol::PacketId::S_CREW_DONATE, res);
        return;
    }

    if (amount < 100) {
        res.set_success(false);
        res.set_message("최소 기부 금액은 100 크레딧입니다.");
        user->Send(Protocol::PacketId::S_CREW_DONATE, res);
        return;
    }

    auto crew = crewManager_->GetCrew(crewId);
    if (!crew) {
        res.set_success(false);
        res.set_message("크루 정보를 찾을 수 없습니다.");
        user->Send(Protocol::PacketId::S_CREW_DONATE, res);
        return;
    }

    if (crew->GetCrewLevel() >= Crew::MAX_CREW_LEVEL) {
        res.set_success(false);
        res.set_message("크루가 최대 레벨입니다.");
        user->Send(Protocol::PacketId::S_CREW_DONATE, res);
        return;
    }

    if (!economySystem_->SpendMoney(user, amount)) {
        res.set_success(false);
        res.set_message("크레딧이 부족합니다.");
        user->Send(Protocol::PacketId::S_CREW_DONATE, res);
        return;
    }

    int32_t levelUps = crew->AddDonation(amount);
    PersistenceManager::Instance().SaveCrewDonation(crewId, crew->GetCrewLevel(), crew->GetCrewExp(),
                                                    crew->GetTotalDonations());

    res.set_success(true);
    res.set_message("기부 완료! +" + std::to_string(amount) + " 크레딧");
    res.set_my_total_donated(amount);
    res.set_crew_level(crew->GetCrewLevel());
    res.set_crew_exp(crew->GetCrewExp());
    user->Send(Protocol::PacketId::S_CREW_DONATE, res);

    if (levelUps > 0) {
        // 온라인 멤버 크루 버프 갱신
        auto buffs = crew->CalculateBuffs();
        for (uint64_t memberId : crew->GetMemberIds()) {
            auto member = userManager_->FindUser(memberId);
            if (member) {
                member->SetCrewBuffs(buffs.cps_bonus(), buffs.credit_bonus());
            }
        }

        Protocol::S_Chat notice;
        notice.set_nickname("SYSTEM");
        notice.set_message("[크루] " + user->GetNickname() + "님의 기부로 크루 레벨이 " +
                           std::to_string(crew->GetCrewLevel()) + "로 상승했습니다!");
        notice.set_type(Protocol::CHAT_TYPE_CREW);
        crew->Broadcast(Protocol::PacketId::S_CHAT, notice, userManager_.get());

        if (achievementSystem_) {
            achievementSystem_->OnEvent(user, "ON_CREW_LEVELUP");
        }
    }

    user->AddCounter("DONATE_COUNT", 1);
    user->AddCounter("TOTAL_DONATION", amount);
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "DONATE_COUNT", user->GetCounter("DONATE_COUNT"));
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "TOTAL_DONATION",
                                               user->GetCounter("TOTAL_DONATION"));
    if (achievementSystem_) {
        achievementSystem_->OnEvent(user, "ON_CREW_DONATE");
    }
}

void GameLogic::ProcessCrewInfo(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    int32_t crewId = user->GetCrewId();
    if (crewId == 0) {
        Protocol::S_CrewInfo res;
        res.set_crew_id(0);
        user->Send(Protocol::PacketId::S_CREW_INFO, res);
        return;
    }

    auto crew = crewManager_->GetCrew(crewId);
    if (!crew) return;

    Protocol::S_CrewInfo res;
    res.set_crew_id(crew->GetCrewId());
    res.set_name(crew->GetName());
    res.set_crew_level(crew->GetCrewLevel());
    res.set_crew_exp(crew->GetCrewExp());
    res.set_exp_to_next(crew->GetExpToNext());
    res.set_total_donations(crew->GetTotalDonations());

    res.set_master_name(crew->GetLeaderName());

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

void GameLogic::ProcessCrewRanking(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    auto allCrews = crewManager_->GetAllCrews();
    std::sort(allCrews.begin(), allCrews.end(), [](const std::shared_ptr<Crew>& a, const std::shared_ptr<Crew>& b) {
        if (a->GetCrewLevel() != b->GetCrewLevel()) return a->GetCrewLevel() > b->GetCrewLevel();
        return a->GetTotalDonations() > b->GetTotalDonations();
    });

    Protocol::S_CrewRanking res;
    int rank = 1;
    for (const auto& crew : allCrews) {
        if (rank > 50) break;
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

void GameLogic::ProcessUpdateCrewNotice(uint32_t sessionId, const std::string& notice) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_UpdateCrewNotice res;
    int32_t crewId = user->GetCrewId();
    if (crewId == 0) {
        res.set_success(false);
        res.set_message("소속된 크루가 없습니다.");
        user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);
        return;
    }

    auto crew = crewManager_->GetCrew(crewId);
    if (!crew) {
        res.set_success(false);
        res.set_message("크루 정보를 찾을 수 없습니다.");
        user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);
        return;
    }

    if (!crew->IsLeaderOrSubMaster(user->GetPlayerId())) {
        res.set_success(false);
        res.set_message("공지 수정 권한이 없습니다.");
        user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);
        return;
    }

    if (notice.length() > 200) {
        res.set_success(false);
        res.set_message("공지는 200자 이하로 입력해주세요.");
        user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);
        return;
    }

    crew->SetNotice(notice);
    PersistenceManager::Instance().SaveCrewNotice(crewId, notice);

    res.set_success(true);
    res.set_message("공지가 수정되었습니다.");
    user->Send(Protocol::PacketId::S_UPDATE_CREW_NOTICE, res);
}

void GameLogic::ProcessChangeCrewRole(uint32_t sessionId, uint64_t targetUid, int32_t newRole) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_ChangeCrewRole res;
    int32_t crewId = user->GetCrewId();
    if (crewId == 0) {
        res.set_success(false);
        res.set_message("소속된 크루가 없습니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    auto crew = crewManager_->GetCrew(crewId);
    if (!crew) {
        res.set_success(false);
        res.set_message("크루 정보를 찾을 수 없습니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    if (crew->GetLeaderId() != user->GetPlayerId()) {
        res.set_success(false);
        res.set_message("역할 변경은 크루장만 가능합니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    if (targetUid == user->GetPlayerId()) {
        res.set_success(false);
        res.set_message("자신의 역할은 변경할 수 없습니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    if (!crew->IsMember(targetUid)) {
        res.set_success(false);
        res.set_message("해당 유저는 크루원이 아닙니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    if (newRole != Protocol::ROLE_MEMBER && newRole != Protocol::ROLE_SUB_MASTER) {
        res.set_success(false);
        res.set_message("일반/간부 역할만 지정할 수 있습니다.");
        user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
        return;
    }

    crew->SetMemberRole(targetUid, static_cast<Protocol::CrewRole>(newRole));
    PersistenceManager::Instance().UpdateUserCrewRole(targetUid, newRole);

    std::string roleName = (newRole == Protocol::ROLE_SUB_MASTER) ? "간부" : "일반";
    res.set_success(true);
    res.set_message("역할이 " + roleName + "(으)로 변경되었습니다.");
    user->Send(Protocol::PacketId::S_CHANGE_CREW_ROLE, res);
}

void GameLogic::ProcessCrewPendingList(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    int32_t crewId = user->GetCrewId();
    auto crew = crewManager_->GetCrew(crewId);
    if (!crew) return;

    if (!crew->IsLeaderOrSubMaster(user->GetPlayerId())) return;

    Protocol::S_CrewPendingList res;
    auto pendingList = crew->GetPendingRequests();
    for (const auto& pending : pendingList) {
        auto* info = res.add_pending_list();
        info->set_player_uid(pending.playerId);
        info->set_nickname(pending.nickname);
        info->set_level(pending.level);
        info->set_infamy_level(pending.infamyLevel);
    }
    user->Send(Protocol::PacketId::S_CREW_PENDING_LIST, res);
}

// =============================================================
// [5] 성장/툴 관련
// =============================================================

void GameLogic::ProcessUpgradeHardware(uint32_t sessionId, int32_t type) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    int32_t prevLevel = (type == 1) ? user->GetCpuLevel() : (type == 2) ? user->GetRamLevel() : user->GetNetworkLevel();
    growthSystem_->TryUpgrade(user, type);
    int32_t newLevel = (type == 1) ? user->GetCpuLevel() : (type == 2) ? user->GetRamLevel() : user->GetNetworkLevel();
    if (newLevel > prevLevel && achievementSystem_) {
        achievementSystem_->OnEvent(user, "ON_UPGRADE_HW");
    }
}

void GameLogic::ProcessToolList(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_ToolList res;
    for (int toolId : user->GetOwnedTools()) {
        auto* info = res.add_tools();
        info->set_tool_id(toolId);
        const auto& equipped = user->GetEquippedTools();
        bool isEquipped = std::find(equipped.begin(), equipped.end(), toolId) != equipped.end();
        info->set_is_equipped(isEquipped);
    }
    for (int toolId : user->GetEquippedTools()) {
        res.add_equipped_tools(toolId);
    }
    res.set_max_slots(user->GetMaxToolSlots());

    user->Send(Protocol::PacketId::S_TOOL_LIST, res);
}

void GameLogic::ProcessBuyTool(uint32_t sessionId, int32_t toolId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_BuyTool res;
    res.set_tool_id(toolId);

    if (user->HasTool(toolId)) {
        res.set_success(false);
        res.set_remain_credits(user->GetCredits());
        res.set_message("이미 보유한 툴입니다.");
        user->Send(Protocol::PacketId::S_BUY_TOOL, res);
        return;
    }

    const ToolData* toolData = DataManager::Instance().GetTool(toolId);
    if (!toolData) {
        res.set_success(false);
        res.set_remain_credits(user->GetCredits());
        res.set_message("존재하지 않는 툴입니다.");
        user->Send(Protocol::PacketId::S_BUY_TOOL, res);
        return;
    }

    if (!economySystem_->SpendMoney(user, toolData->price)) {
        res.set_success(false);
        res.set_remain_credits(user->GetCredits());
        res.set_message("크레딧이 부족합니다.");
        user->Send(Protocol::PacketId::S_BUY_TOOL, res);
        return;
    }

    user->AddOwnedTool(toolId);
    PersistenceManager::Instance().AddUserTool(user->GetPlayerId(), toolId);

    res.set_success(true);
    res.set_remain_credits(user->GetCredits());
    res.set_message("구매 완료!");
    user->Send(Protocol::PacketId::S_BUY_TOOL, res);

    LogManager::Instance().LogToolTransaction(user->GetPlayerId(), user->GetLevel(), toolId, toolData->grade, "BUY",
                                              toolData->price, "", user->GetCredits());

    if (achievementSystem_) {
        achievementSystem_->OnEvent(user, "ON_OBTAIN_TOOL");
    }
}

void GameLogic::ProcessEquipTool(uint32_t sessionId, int32_t toolId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_EquipTool res;
    res.set_tool_id(toolId);

    if (!user->HasTool(toolId)) {
        res.set_success(false);
        res.set_message("보유하지 않은 툴입니다.");
        user->Send(Protocol::PacketId::S_EQUIP_TOOL, res);
        return;
    }

    if (!user->EquipTool(toolId)) {
        res.set_success(false);
        res.set_message("장착에 실패했습니다. (이미 장착 중이거나 슬롯 부족)");
        user->Send(Protocol::PacketId::S_EQUIP_TOOL, res);
        return;
    }

    PersistenceManager::Instance().SaveEquippedTools(
        user->GetPlayerId(), std::vector<int>(user->GetEquippedTools().begin(), user->GetEquippedTools().end()));

    res.set_success(true);
    res.set_message("장착 완료!");
    for (int id : user->GetEquippedTools()) {
        res.add_equipped_tools(id);
    }
    user->Send(Protocol::PacketId::S_EQUIP_TOOL, res);
}

void GameLogic::ProcessUnequipTool(uint32_t sessionId, int32_t toolId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_UnequipTool res;
    res.set_tool_id(toolId);

    if (!user->UnequipTool(toolId)) {
        res.set_success(false);
        res.set_message("장착 해제에 실패했습니다. (장착되지 않은 툴)");
        user->Send(Protocol::PacketId::S_UNEQUIP_TOOL, res);
        return;
    }

    PersistenceManager::Instance().SaveEquippedTools(
        user->GetPlayerId(), std::vector<int>(user->GetEquippedTools().begin(), user->GetEquippedTools().end()));

    res.set_success(true);
    res.set_message("장착 해제 완료!");
    for (int id : user->GetEquippedTools()) {
        res.add_equipped_tools(id);
    }
    user->Send(Protocol::PacketId::S_UNEQUIP_TOOL, res);
}

// =============================================================
// [6] 메가코프 관련
// =============================================================

void GameLogic::ProcessEnterMegaCorp(uint32_t sessionId, int32_t stageId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!megaCorpSystem_) return;

    // 전투 전 누적 크레딧/경험치 반영 (클라이언트와 DPS 동기화)
    if (economySystem_) {
        economySystem_->ApplyAccumulatedCredits(user);
    }

    auto result = megaCorpSystem_->EnterStage(user, stageId);

    Protocol::S_EnterMegaCorp res;
    res.set_success(result.success);
    res.set_stage_id(result.stageId);
    res.set_stage_name(result.stageName);
    res.set_boss_hp(result.bossHp);
    res.set_time_limit(result.timeLimit);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_ENTER_MEGACORP, res);
}

void GameLogic::ProcessClearMegaCorp(uint32_t sessionId, int32_t stageId, int64_t damageDealt) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!megaCorpSystem_) return;

    auto result = megaCorpSystem_->ClearStage(user, stageId, damageDealt);

    Protocol::S_ClearMegaCorp res;
    res.set_success(result.success);
    res.set_stage_id(result.stageId);
    res.set_is_first_clear(result.isFirstClear);
    res.set_reward_credit(result.rewardCredit);
    res.set_credit_per_sec(result.creditPerSec);
    res.set_next_stage_id(result.nextStageId);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_CLEAR_MEGACORP, res);

    if (result.success && achievementSystem_) {
        achievementSystem_->OnEvent(user, "ON_STAGE_CLEAR");
    }
}

void GameLogic::ProcessFailMegaCorp(uint32_t sessionId, int32_t stageId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!megaCorpSystem_) return;

    auto result = megaCorpSystem_->FailStage(user, stageId);

    Protocol::S_FailMegaCorp res;
    res.set_success(result.success);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_FAIL_MEGACORP, res);
}

void GameLogic::ProcessMegaCorpInfo(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!megaCorpSystem_) return;

    auto result = megaCorpSystem_->GetInfo(user);

    Protocol::S_MegaCorpInfo res;
    res.set_current_stage_id(result.currentStageId);
    res.set_max_cleared_id(result.maxClearedId);
    res.set_total_credit_per_sec(result.totalCreditPerSec);

    user->Send(Protocol::PacketId::S_MEGACORP_INFO, res);
}

// =============================================================
// [7] 악명 관련
// =============================================================

void GameLogic::ProcessFormat(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!infamySystem_) return;

    auto result = infamySystem_->Format(user);

    Protocol::S_Format res;
    res.set_success(result.success);
    res.set_new_infamy_level(result.newInfamyLevel);
    res.set_earned_points(result.earnedPoints);
    res.set_total_points(result.totalPoints);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_FORMAT, res);

    if (result.success) {
        Protocol::S_PlayerInfo info;
        info.set_player_uid(user->GetPlayerId());
        info.set_nickname(user->GetNickname());
        info.set_credits(user->GetCredits());
        info.set_dia(user->GetDia());
        info.set_level(user->GetLevel());
        info.set_exp(user->GetExp());
        info.set_cpu_level(user->GetCpuLevel());
        info.set_ram_level(user->GetRamLevel());
        info.set_network_level(user->GetNetworkLevel());
        info.set_crew_id(user->GetCrewId());
        info.set_threat_level(user->CalculateThreatLevel());
        info.set_infamy_level(user->GetInfamyLevel());
        info.set_infamy_points(user->GetInfamyPoints());
        for (int skillId : user->GetSkills()) {
            info.add_skills(skillId);
        }
        user->Send(Protocol::PacketId::S_PLAYER_INFO, info);

        // 메가코프 상태 동기화 (MaxClearedId=0, CurrentStageId=7001 리셋 반영)
        if (megaCorpSystem_) {
            auto megaResult = megaCorpSystem_->GetInfo(user);
            Protocol::S_MegaCorpInfo megaInfo;
            megaInfo.set_current_stage_id(megaResult.currentStageId);
            megaInfo.set_max_cleared_id(megaResult.maxClearedId);
            megaInfo.set_total_credit_per_sec(megaResult.totalCreditPerSec);
            user->Send(Protocol::PacketId::S_MEGACORP_INFO, megaInfo);
        }
    }

    if (result.success && achievementSystem_) {
        user->AddCounter("PRESTIGE_COUNT", 1);
        PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "PRESTIGE_COUNT",
                                                   user->GetCounter("PRESTIGE_COUNT"));
        achievementSystem_->OnEvent(user, "ON_PRESTIGE");
    }
}

void GameLogic::ProcessBuySkill(uint32_t sessionId, int32_t skillId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!infamySystem_) return;

    auto result = infamySystem_->BuySkill(user, skillId);

    Protocol::S_BuySkill res;
    res.set_success(result.success);
    res.set_skill_id(result.skillId);
    res.set_remain_points(result.remainPoints);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_BUY_SKILL, res);
}

// =============================================================
// [8] 일일 던전 관련
// =============================================================

void GameLogic::ProcessDailyDungeonInfo(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!dailyDungeonSystem_) return;

    dailyDungeonSystem_->CheckAndResetDaily(user);

    Protocol::S_DailyDungeonInfo res;
    res.set_credit_clears_left(dailyDungeonSystem_->GetRemainingClears(user, DailyDungeonSystem::DUNGEON_CREDIT));
    res.set_tool_clears_left(dailyDungeonSystem_->GetRemainingClears(user, DailyDungeonSystem::DUNGEON_TOOL));
    res.set_max_clears(DailyDungeonSystem::MAX_DAILY_CLEARS);

    user->Send(Protocol::PacketId::S_DAILY_DUNGEON_INFO, res);
}

void GameLogic::ProcessEnterDailyDungeon(uint32_t sessionId, int32_t dungeonType, int32_t difficulty) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!dailyDungeonSystem_) return;

    auto result = dailyDungeonSystem_->EnterDungeon(user, dungeonType, difficulty);

    Protocol::S_EnterDailyDungeon res;
    res.set_success(result.success);
    res.set_dungeon_type(dungeonType);
    res.set_difficulty(difficulty);
    res.set_message(result.message);

    user->Send(Protocol::PacketId::S_ENTER_DAILY_DUNGEON, res);
}

void GameLogic::ProcessClearDailyDungeon(uint32_t sessionId, int32_t dungeonType, int32_t difficulty) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!dailyDungeonSystem_) return;

    auto result = dailyDungeonSystem_->ClearDungeon(user, dungeonType, difficulty);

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
// [9] 월드 이벤트 관련
// =============================================================

void GameLogic::ProcessWorldEventInfo(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!worldEventSystem_) return;

    auto events = worldEventSystem_->GetActiveEvents();

    Protocol::S_WorldEventInfo res;
    auto now = std::chrono::steady_clock::now();
    for (const auto& event : events) {
        auto* data = res.add_active_events();
        data->set_event_id(event.eventId);
        data->set_event_type(event.eventType);
        data->set_event_name(event.eventName);
        data->set_description(event.description);
        data->set_credit_multiplier(event.creditMultiplier);

        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - event.startTime).count();
        int32_t remaining = event.durationSeconds - static_cast<int32_t>(elapsed);
        data->set_remaining_seconds(remaining > 0 ? remaining : 0);
    }

    user->Send(Protocol::PacketId::S_WORLD_EVENT_INFO, res);
}

// =============================================================
// [10] 업적 관련
// =============================================================

void GameLogic::ProcessAchievementList(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!achievementSystem_) return;

    auto& dm = DataManager::Instance();
    const auto& allAch = dm.GetAllAchievements();

    Protocol::S_AchievementList res;
    for (const auto& [id, ach] : allAch) {
        auto* info = res.add_achievements();
        info->set_id(ach.id);
        info->set_name(ach.name);
        info->set_description(ach.description);
        info->set_completed(user->IsAchievementCompleted(ach.id));
        info->set_current_value(achievementSystem_->EvaluateCheckKey(user, ach.checkKey));
        info->set_target_value(static_cast<int64_t>(ach.targetValue));
        info->set_reward_type(ach.rewardType);
        info->set_reward_value(ach.rewardValue);
    }

    user->Send(Protocol::PacketId::S_ACHIEVEMENT_LIST, res);
}

// =============================================================
// [11] 기타
// =============================================================

void GameLogic::ProcessChangeNickname(uint32_t sessionId, const std::string& newNickname) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    int count = Utf8Length(newNickname);

    if (count < 2 || count > 20) {
        Protocol::S_ChangeNickname res;
        res.set_success(false);
        res.set_message("닉네임은 2~12자 사이여야 합니다.");
        user->Send(Protocol::PacketId::S_CHANGE_NICKNAME, res);
        return;
    }

    int32_t cost = 0;
    if (user->GetDia() < cost) {
        Protocol::S_ChangeNickname res;
        res.set_success(false);
        res.set_message("다이아가 부족합니다.");
        user->Send(Protocol::PacketId::S_CHANGE_NICKNAME, res);
        return;
    }

    std::string oldNickname = user->GetNickname();
    auto* um = userManager_.get();
    auto* lm = leaderboardManager_.get();
    PersistenceManager::Instance().UpdateNickname(
        user->GetPlayerId(), newNickname, [user, newNickname, oldNickname, cost, um, lm](bool success) {
            if (!user) return;

            Protocol::S_ChangeNickname res;
            if (success) {
                if (cost > 0) user->SetDia(user->GetDia() - cost);
                user->SetNickname(newNickname);
                um->UpdateNickname(user->GetPlayerId(), oldNickname, newNickname);

                if (lm) {
                    auto pid = user->GetPlayerId();
                    auto level = user->GetLevel();
                    auto credits = user->GetCredits();
                    auto infamyLevel = user->GetInfamyLevel();
                    auto infamyPoints = user->GetInfamyPoints();
                    PersistenceManager::Instance().PushAsyncTask([lm, pid, oldNickname, newNickname, level, credits, infamyLevel, infamyPoints]() {
                        lm->RenamePlayer(pid, oldNickname, newNickname, level, credits, infamyLevel, infamyPoints);
                    });
                }

                res.set_success(true);
                res.set_new_nickname(newNickname);
                res.set_message("닉네임이 변경되었습니다.");
            } else {
                res.set_success(false);
                res.set_message("이미 존재하는 닉네임입니다.");
            }
            user->Send(Protocol::PacketId::S_CHANGE_NICKNAME, res);
        });
}

void GameLogic::ProcessChangeProfileIcon(uint32_t sessionId, int32_t newIconId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (newIconId > 100) {
        Protocol::S_ChangeProfileIcon res;
        res.set_success(false);
        res.set_message("아이콘 설정 오류");
        user->Send(Protocol::PacketId::S_CHANGE_PROFILE_ICON, res);
        return;
    }

    PersistenceManager::Instance().UpdateProfileIcon(user->GetPlayerId(), newIconId, [user, newIconId](bool success) {
        if (!user) return;

        Protocol::S_ChangeProfileIcon res;
        if (success) {
            user->SetIconId(newIconId);

            res.set_success(true);
            res.set_icon_id(newIconId);
            res.set_message("프로필 아이콘이 변경되었습니다.");
        } else {
            res.set_success(false);
            res.set_message("아이콘 설정 오류");
        }
        user->Send(Protocol::PacketId::S_CHANGE_PROFILE_ICON, res);
    });
}

void GameLogic::ProcessManualClick(uint32_t sessionId, int32_t clickCount) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    auto result = economySystem_->ProcessManualClickBatch(user, clickCount);

    // 1. S_ManualClick 먼저 전송 (시각 효과 트리거)
    Protocol::S_ManualClick res;
    res.set_success(result.success);
    res.set_earned_credits(result.earnedCredits);
    res.set_processed_clicks(result.processedClicks);
    res.set_message(result.message);
    user->Send(Protocol::PacketId::S_MANUAL_CLICK, res);

    // 2. S_UPDATE_GOODS 이후 전송 (크레딧/exp 동기화, 롤백 방지)
    // 레벨업 시 ProcessLevelUp이 S_PLAYER_INFO(절댓값)를 보내므로 이중 적용 방지: exp/level=0
    if (result.success && result.earnedCredits > 0) {
        Protocol::S_UpdateGoods syncPkt;
        syncPkt.set_current_credits(result.earnedCredits);
        syncPkt.set_current_exp(result.levelDelta == 0 ? static_cast<uint64_t>(result.expDelta) : 0);
        syncPkt.set_current_level(0);
        syncPkt.set_is_delta(true);
        user->Send(Protocol::PacketId::S_UPDATE_GOODS, syncPkt);
    }
}

void GameLogic::ProcessLeaderboard(uint32_t sessionId, int32_t type) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    if (!leaderboardManager_) return;

    auto entries = leaderboardManager_->GetTopN(type, 50);
    int32_t myRank = leaderboardManager_->GetRank(type, user->GetPlayerId(), user->GetNickname());
    int64_t myScore = leaderboardManager_->GetScore(type, user->GetPlayerId(), user->GetNickname());

    Protocol::S_Leaderboard res;
    res.set_type(type);
    res.set_my_rank(myRank);
    res.set_my_score(myScore);

    for (const auto& e : entries) {
        auto* entry = res.add_entries();
        entry->set_rank(e.rank);
        entry->set_player_id(e.playerId);
        entry->set_nickname(e.nickname);
        entry->set_score(e.score);
        entry->set_level(0);
    }

    user->Send(Protocol::PacketId::S_LEADERBOARD, res);
}

// =============================================================
// 튜토리얼 / 엔딩
// =============================================================

void GameLogic::ProcessTutorialClear(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    // 이미 튜토리얼 완료 (level > 0)
    if (user->GetLevel() > 0) {
        Protocol::S_TutorialClear res;
        res.set_success(true);
        user->Send(Protocol::PacketId::S_TUTORIAL_CLEAR, res);
        return;
    }

    // 레벨 1로 설정 후 저장 (L1 + L2 + DB)
    user->SetLevel(1);
    PersistenceManager::Instance().SaveUserLevelExp(user->GetPlayerId(), 1, user->GetExp());

    // 튜토리얼 다이얼로그 언락 저장 (dialog_id=9001)
    user->UnlockDialog(9001);
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "DIALOG_9001", 1);

    Protocol::S_TutorialClear res;
    res.set_success(true);
    user->Send(Protocol::PacketId::S_TUTORIAL_CLEAR, res);

    // 레벨 변경을 클라이언트에 동기화 (goodsForSync 기준값 갱신)
    Protocol::S_UpdateGoods syncPkt;
    syncPkt.set_current_credits(user->GetCredits());
    syncPkt.set_current_dia(user->GetDia());
    syncPkt.set_current_exp(user->GetExp());
    syncPkt.set_current_level(user->GetLevel());
    user->Send(Protocol::PacketId::S_UPDATE_GOODS, syncPkt);
}

void GameLogic::ProcessEndingReq(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_Ending res;
    if (user->GetMaxClearedId() < 7500) {
        res.set_success(false);
        res.set_message("최고 스테이지를 클리어해야 합니다.");
    } else {
        res.set_success(true);
        res.set_message("엔딩을 달성했습니다!");

        // 엔딩 다이얼로그 언락 저장 (dialog_id=9002)
        user->UnlockDialog(9002);
        PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "DIALOG_9002", 1);
    }
    user->Send(Protocol::PacketId::S_ENDING, res);
}

void GameLogic::ProcessDialogClear(uint32_t sessionId, int32_t dialogId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    Protocol::S_DialogClear res;

    // 유효한 dialog_id인지 확인
    if (!DataManager::Instance().GetDialog(dialogId)) {
        res.set_success(false);
        user->Send(Protocol::PacketId::S_DIALOG_CLEAR, res);
        return;
    }

    user->UnlockDialog(dialogId);
    PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), "DIALOG_" + std::to_string(dialogId), 1);

    res.set_success(true);
    user->Send(Protocol::PacketId::S_DIALOG_CLEAR, res);
}

void GameLogic::ProcessCpsBoostList(uint32_t sessionId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    const auto& CpsBoostDataList = DataManager::Instance().GetAllCpsBoosts();

    Protocol::S_CpsBoostList res;
    for (const auto& i : CpsBoostDataList) {
        auto* item = res.add_items();
        item->set_id(i.second.id);
        item->set_label(i.second.label);
        item->set_hours(i.second.hours);
        item->set_dia_cost(i.second.diaCost);
        item->set_bonus_percent(i.second.bonusPercent);
        item->set_description(i.second.description);
    }

    user->Send(Protocol::PacketId::S_CPS_BOOST_LIST, res);
}

void GameLogic::ProcessBuyCpsBoost(uint32_t sessionId, int32_t boostId) {
    auto session = g_Server->GetSession(sessionId);
    if (!session) return;

    auto user = userManager_->FindUser(session->GetPlayerId());
    if (!user) return;

    const CpsBoostData* data = DataManager::Instance().GetCpsBoost(boostId);
    if (!data) {
        Protocol::S_BuyCpsBoost res;
        res.set_success(false);
        res.set_message("잘못된 id");
        user->Send(Protocol::PacketId::S_BUY_CPS_BOOST, res);
        return;
    }

    int64_t dia = user->GetDia();
    int32_t diaCost = data->diaCost;
    if (dia < diaCost) {
        Protocol::S_BuyCpsBoost res;
        res.set_success(false);
        res.set_message("다이아 부족");
        user->Send(Protocol::PacketId::S_BUY_CPS_BOOST, res);
        return;
    }

    int64_t earnedCredits =
        static_cast<int64_t>(user->CalculateCPS() * data->hours * 3600 * (1 + data->bonusPercent / 100.0));
    user->SetDia(dia - diaCost);
    user->SetCredits(earnedCredits + user->GetCredits());
    PersistenceManager::Instance().SaveUserCreditsAndDia(user->GetPlayerId(), user->GetCredits(), user->GetDia());

    Protocol::S_BuyCpsBoost res;
    res.set_success(true);
    res.set_boost_id(boostId);
    res.set_earned_credits(earnedCredits);
    res.set_remain_dia(dia - diaCost);
    res.set_message("크레딧 구매 성공");
    user->Send(Protocol::PacketId::S_BUY_CPS_BOOST, res);

    // goodsForSync 갱신: 절댓값 S_UPDATE_GOODS로 클라이언트 베이스라인 동기화
    Protocol::S_UpdateGoods syncPkt;
    syncPkt.set_current_credits(user->GetCredits());
    syncPkt.set_current_dia(user->GetDia());
    syncPkt.set_current_exp(user->GetExp());
    syncPkt.set_current_level(user->GetLevel());
    syncPkt.set_is_delta(false);
    user->Send(Protocol::PacketId::S_UPDATE_GOODS, syncPkt);
}