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
    static void HandleCrewDonateReq(std::shared_ptr<ClientSession> session, const Protocol::C_CrewDonate& pkt);
    static void HandleCrewInfoReq(std::shared_ptr<ClientSession> session, const Protocol::C_CrewInfo& pkt);
    static void HandleCrewRankingReq(std::shared_ptr<ClientSession> session, const Protocol::C_CrewRanking& pkt);
    static void HandleUpdateCrewNoticeReq(std::shared_ptr<ClientSession> session,
                                          const Protocol::C_UpdateCrewNotice& pkt);
    static void HandleChangeCrewRoleReq(std::shared_ptr<ClientSession> session, const Protocol::C_ChangeCrewRole& pkt);
    static void HandleCrewPendingListReq(std::shared_ptr<ClientSession> session,
                                         const Protocol::C_CrewPendingList& pkt);
    static void HandleUpgradeHardwareReq(std::shared_ptr<ClientSession> session,
                                         const Protocol::C_UpgradeHardware& pkt);

    // [6] 메가코프 관련 핸들러
    static void HandleEnterMegaCorpReq(std::shared_ptr<ClientSession> session, const Protocol::C_EnterMegaCorp& pkt);
    static void HandleClearMegaCorpReq(std::shared_ptr<ClientSession> session, const Protocol::C_ClearMegaCorp& pkt);
    static void HandleFailMegaCorpReq(std::shared_ptr<ClientSession> session, const Protocol::C_FailMegaCorp& pkt);
    static void HandleMegaCorpInfoReq(std::shared_ptr<ClientSession> session, const Protocol::C_MegaCorpInfo& pkt);

    // [7] 툴 관련 핸들러
    static void HandleToolListReq(std::shared_ptr<ClientSession> session, const Protocol::C_ToolList& pkt);
    static void HandleBuyToolReq(std::shared_ptr<ClientSession> session, const Protocol::C_BuyTool& pkt);
    static void HandleEquipToolReq(std::shared_ptr<ClientSession> session, const Protocol::C_EquipTool& pkt);
    static void HandleUnequipToolReq(std::shared_ptr<ClientSession> session, const Protocol::C_UnequipTool& pkt);

    // [8] 악명 관련 핸들러
    static void HandleFormatReq(std::shared_ptr<ClientSession> session, const Protocol::C_Format& pkt);
    static void HandleBuySkillReq(std::shared_ptr<ClientSession> session, const Protocol::C_BuySkill& pkt);

    // [9] 일일 던전 관련 핸들러
    static void HandleDailyDungeonInfoReq(std::shared_ptr<ClientSession> session,
                                          const Protocol::C_DailyDungeonInfo& pkt);
    static void HandleEnterDailyDungeonReq(std::shared_ptr<ClientSession> session,
                                           const Protocol::C_EnterDailyDungeon& pkt);
    static void HandleClearDailyDungeonReq(std::shared_ptr<ClientSession> session,
                                           const Protocol::C_ClearDailyDungeon& pkt);

    // [10] 월드 이벤트 관련 핸들러
    static void HandleWorldEventInfoReq(std::shared_ptr<ClientSession> session, const Protocol::C_WorldEventInfo& pkt);

    // [11] 업적 관련 핸들러
    static void HandleAchievementListReq(std::shared_ptr<ClientSession> session,
                                         const Protocol::C_AchievementList& pkt);

    // [12] 수동 클릭 관련 핸들러
    static void HandleManualClickReq(std::shared_ptr<ClientSession> session, const Protocol::C_ManualClick& pkt);

    static void HandleChangeNicknameReq(std::shared_ptr<ClientSession> session, const Protocol::C_ChangeNickname& pkt);
    static void HandleChangeProfileIconReq(std::shared_ptr<ClientSession> session,
                                           const Protocol::C_ChangeProfileIcon& pkt);

    // [13] 리더보드 핸들러
    static void HandleLeaderboardReq(std::shared_ptr<ClientSession> session, const Protocol::C_Leaderboard& pkt);

    // [14] 튜토리얼 / 엔딩 / 다이얼로그 핸들러
    static void HandleTutorialClearReq(std::shared_ptr<ClientSession> session, const Protocol::C_TutorialClear& pkt);
    static void HandleEndingReq(std::shared_ptr<ClientSession> session, const Protocol::C_EndingReq& pkt);
    static void HandleDialogClearReq(std::shared_ptr<ClientSession> session, const Protocol::C_DialogClear& pkt);

    static void HandleCpsBoostListReq(std::shared_ptr<ClientSession> session, const Protocol::C_CpsBoostList& pkt);
    static void HandleBuyCpsBoostReq(std::shared_ptr<ClientSession> session, const Protocol::C_BuyCpsBoost& pkt);

    // [15] 계정 삭제
    static void HandleDeleteAccountReq(std::shared_ptr<ClientSession> session, const Protocol::C_DeleteAccount& pkt);
};