#include "Command.h"

#include "../Game/GameLogic.h"

// =============================================================
// [1] 인증/접속 관련
// =============================================================

void LoginSuccessCommand::Execute(GameLogic& logic) {
    logic.ProcessLoginSuccess(sessionId_, playerId_, nickname_, crewId_);
}

void LogoutCommand::Execute(GameLogic& logic) {
    logic.ProcessLogout(sessionId_);
}

void EnterGameLoadedCommand::Execute(GameLogic& logic) {
    logic.ProcessEnterGameLoaded(sessionId_, data_);
}

// =============================================================
// [2] 채팅 관련
// =============================================================

void ChatCommand::Execute(GameLogic& logic) {
    logic.ProcessChat(sessionId_, message_, type_, targetUid_);
}

void WhisperCommand::Execute(GameLogic& logic) {
    logic.ProcessWhisper(sessionId_, targetNick_, message_);
}

// =============================================================
// [3] 룸 관련
// =============================================================

void EnterRoomCommand::Execute(GameLogic& logic) {
    logic.ProcessEnterRoom(sessionId_, roomId_, password_);
}

void LeaveRoomCommand::Execute(GameLogic& logic) {
    logic.ProcessLeaveRoom(sessionId_);
}

void CreateRoomCommand::Execute(GameLogic& logic) {
    logic.ProcessCreateRoom(sessionId_, title_, password_, maxUserCount_);
}

void RoomListCommand::Execute(GameLogic& logic) {
    logic.ProcessRoomList(sessionId_);
}

// =============================================================
// [4] 크루 관련
// =============================================================

void CreateCrewCommand::Execute(GameLogic& logic) {
    logic.ProcessCreateCrew(sessionId_, name_, notice_);
}

void CrewListCommand::Execute(GameLogic& logic) {
    logic.ProcessCrewList(sessionId_, keyword_);
}

void JoinCrewReqCommand::Execute(GameLogic& logic) {
    logic.ProcessJoinCrewReq(sessionId_, crewId_);
}

void JoinCrewAcceptCommand::Execute(GameLogic& logic) {
    logic.ProcessJoinCrewAccept(sessionId_, targetUid_, isAccept_);
}

void CrewMemberListCommand::Execute(GameLogic& logic) {
    logic.ProcessCrewMemberList(sessionId_);
}

void KickCrewMemberCommand::Execute(GameLogic& logic) {
    logic.ProcessKickCrewMember(sessionId_, targetUid_);
}

void LeaveCrewCommand::Execute(GameLogic& logic) {
    logic.ProcessLeaveCrew(sessionId_);
}

void CrewDonateCommand::Execute(GameLogic& logic) {
    logic.ProcessCrewDonate(sessionId_, amount_);
}

void CrewInfoCommand::Execute(GameLogic& logic) {
    logic.ProcessCrewInfo(sessionId_);
}

void CrewRankingCommand::Execute(GameLogic& logic) {
    logic.ProcessCrewRanking(sessionId_);
}

void UpdateCrewNoticeCommand::Execute(GameLogic& logic) {
    logic.ProcessUpdateCrewNotice(sessionId_, notice_);
}

void ChangeCrewRoleCommand::Execute(GameLogic& logic) {
    logic.ProcessChangeCrewRole(sessionId_, targetUid_, newRole_);
}

void CrewPendingListCommand::Execute(GameLogic& logic) {
    logic.ProcessCrewPendingList(sessionId_);
}

// =============================================================
// [5] 성장/툴 관련
// =============================================================

void UpgradeHardwareCommand::Execute(GameLogic& logic) {
    logic.ProcessUpgradeHardware(sessionId_, type_);
}

void ToolListCommand::Execute(GameLogic& logic) {
    logic.ProcessToolList(sessionId_);
}

void BuyToolCommand::Execute(GameLogic& logic) {
    logic.ProcessBuyTool(sessionId_, toolId_);
}

void EquipToolCommand::Execute(GameLogic& logic) {
    logic.ProcessEquipTool(sessionId_, toolId_);
}

void UnequipToolCommand::Execute(GameLogic& logic) {
    logic.ProcessUnequipTool(sessionId_, toolId_);
}

// =============================================================
// [6] 메가코프 관련
// =============================================================

void EnterMegaCorpCommand::Execute(GameLogic& logic) {
    logic.ProcessEnterMegaCorp(sessionId_, stageId_);
}

void ClearMegaCorpCommand::Execute(GameLogic& logic) {
    logic.ProcessClearMegaCorp(sessionId_, stageId_, damageDealt_);
}

void FailMegaCorpCommand::Execute(GameLogic& logic) {
    logic.ProcessFailMegaCorp(sessionId_, stageId_);
}

void MegaCorpInfoCommand::Execute(GameLogic& logic) {
    logic.ProcessMegaCorpInfo(sessionId_);
}

// =============================================================
// [7] 악명 관련
// =============================================================

void FormatCommand::Execute(GameLogic& logic) {
    logic.ProcessFormat(sessionId_);
}

void BuySkillCommand::Execute(GameLogic& logic) {
    logic.ProcessBuySkill(sessionId_, skillId_);
}

// =============================================================
// [8] 일일 던전 관련
// =============================================================

void DailyDungeonInfoCommand::Execute(GameLogic& logic) {
    logic.ProcessDailyDungeonInfo(sessionId_);
}

void EnterDailyDungeonCommand::Execute(GameLogic& logic) {
    logic.ProcessEnterDailyDungeon(sessionId_, dungeonType_, difficulty_);
}

void ClearDailyDungeonCommand::Execute(GameLogic& logic) {
    logic.ProcessClearDailyDungeon(sessionId_, dungeonType_, difficulty_);
}

// =============================================================
// [9] 월드 이벤트 관련
// =============================================================

void WorldEventInfoCommand::Execute(GameLogic& logic) {
    logic.ProcessWorldEventInfo(sessionId_);
}

// =============================================================
// [10] 업적 관련
// =============================================================

void AchievementListCommand::Execute(GameLogic& logic) {
    logic.ProcessAchievementList(sessionId_);
}

// =============================================================
// [11] 기타
// =============================================================

void ChangeNicknameCommand::Execute(GameLogic& logic) {
    logic.ProcessChangeNickname(sessionId_, newNickname_);
}

void ChangeProfileIconCommand::Execute(GameLogic& logic) {
    logic.ProcessChangeProfileIcon(sessionId_, newIconId_);
}

void ManualClickCommand::Execute(GameLogic& logic) {
    logic.ProcessManualClick(sessionId_, clickCount_);
}

void LeaderboardCommand::Execute(GameLogic& logic) {
    logic.ProcessLeaderboard(sessionId_, type_);
}

void TutorialClearCommand::Execute(GameLogic& logic) {
    logic.ProcessTutorialClear(sessionId_);
}

void EndingReqCommand::Execute(GameLogic& logic) {
    logic.ProcessEndingReq(sessionId_);
}

void DialogClearCommand::Execute(GameLogic& logic) {
    logic.ProcessDialogClear(sessionId_, dialogId_);
}

void CpsBoostListCommand::Execute(GameLogic& logic) {
    logic.ProcessCpsBoostList(sessionId_);
}

void BuyCpsBoostCommand::Execute(GameLogic& logic) {
    logic.ProcessBuyCpsBoost(sessionId_, boostId_);
}
