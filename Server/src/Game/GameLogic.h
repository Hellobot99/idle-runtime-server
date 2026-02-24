#pragma once
#include <atomic>
#include <memory>
#include <thread>

#include "../Gen/Protocol.pb.h"
#include "../Utils/Common.h"
#include "../Utils/ThreadSafeQueue.h"

// 전방 선언
class ICommand;
class UserManager;
class RoomManager;
class CrewManager;
class EconomySystem;
class GrowthSystem;
class LevelSystem;
class SocialSystem;
class MegaCorpSystem;
class InfamySystem;
class DailyDungeonSystem;
class WorldEventSystem;
class AchievementSystem;
class LeaderboardManager;

class GameLogic {
   public:
    GameLogic(ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue);
    ~GameLogic();

    void Run();
    void Stop();

    void Initialize();

    // ---------------------------------------------------------
    // [1] 매니저 접근자
    // ---------------------------------------------------------
    RoomManager* GetRoomManager() {
        return roomManager_.get();
    }
    CrewManager* GetCrewManager() {
        return crewManager_.get();
    }
    UserManager* GetUserManager() {
        return userManager_.get();
    }

    // ---------------------------------------------------------
    // [2] 시스템 접근자
    // ---------------------------------------------------------
    GrowthSystem* GetGrowthSystem() {
        return growthSystem_.get();
    }

    EconomySystem* GetEconomySystem() {
        return economySystem_.get();
    }

    LevelSystem* GetLevelSystem() {
        return levelSystem_.get();
    }

    MegaCorpSystem* GetMegaCorpSystem() {
        return megaCorpSystem_.get();
    }

    SocialSystem* GetSocialSystem() {
        return socialSystem_.get();
    }

    InfamySystem* GetInfamySystem() {
        return infamySystem_.get();
    }

    DailyDungeonSystem* GetDailyDungeonSystem() {
        return dailyDungeonSystem_.get();
    }

    WorldEventSystem* GetWorldEventSystem() {
        return worldEventSystem_.get();
    }

    AchievementSystem* GetAchievementSystem() {
        return achievementSystem_.get();
    }

    LeaderboardManager* GetLeaderboardManager() {
        return leaderboardManager_.get();
    }

    // =============================================================
    // [게임 로직 처리 메서드] - Command에서 호출
    // =============================================================

    // 인증/접속
    void ProcessLoginSuccess(uint32_t sessionId, uint64_t playerId, const std::string& nickname, int32_t crewId);
    void ProcessLogout(uint32_t sessionId);
    void ProcessEnterGameLoaded(uint32_t sessionId, const PlayerData& data);

    // 채팅
    void ProcessChat(uint32_t sessionId, const std::string& message, Protocol::ChatType type, uint64_t targetUid);
    void ProcessWhisper(uint32_t sessionId, const std::string& targetNick, const std::string& message);

    // 룸
    void ProcessEnterRoom(uint32_t sessionId, int32_t roomId, const std::string& password = "");
    void ProcessLeaveRoom(uint32_t sessionId);
    void ProcessCreateRoom(uint32_t sessionId, const std::string& title, const std::string& password = "",
                           int32_t max_user_count = 20);
    void ProcessRoomList(uint32_t sessionId);

    // 크루
    void ProcessCreateCrew(uint32_t sessionId, const std::string& name, const std::string& notice);
    void ProcessCrewList(uint32_t sessionId, const std::string& keyword);
    void ProcessJoinCrewReq(uint32_t sessionId, int32_t crewId);
    void ProcessJoinCrewAccept(uint32_t sessionId, uint64_t targetUid, bool isAccept);
    void ProcessCrewMemberList(uint32_t sessionId);
    void ProcessKickCrewMember(uint32_t sessionId, uint64_t targetUid);
    void ProcessLeaveCrew(uint32_t sessionId);
    void ProcessCrewDonate(uint32_t sessionId, int64_t amount);
    void ProcessCrewInfo(uint32_t sessionId);
    void ProcessCrewRanking(uint32_t sessionId);
    void ProcessUpdateCrewNotice(uint32_t sessionId, const std::string& notice);
    void ProcessChangeCrewRole(uint32_t sessionId, uint64_t targetUid, int32_t newRole);
    void ProcessCrewPendingList(uint32_t sessionId);

    // 성장/툴
    void ProcessUpgradeHardware(uint32_t sessionId, int32_t type);
    void ProcessToolList(uint32_t sessionId);
    void ProcessBuyTool(uint32_t sessionId, int32_t toolId);
    void ProcessEquipTool(uint32_t sessionId, int32_t toolId);
    void ProcessUnequipTool(uint32_t sessionId, int32_t toolId);

    // 메가코프
    void ProcessEnterMegaCorp(uint32_t sessionId, int32_t stageId);
    void ProcessClearMegaCorp(uint32_t sessionId, int32_t stageId, int64_t damageDealt);
    void ProcessFailMegaCorp(uint32_t sessionId, int32_t stageId);
    void ProcessMegaCorpInfo(uint32_t sessionId);

    // 악명
    void ProcessFormat(uint32_t sessionId);
    void ProcessBuySkill(uint32_t sessionId, int32_t skillId);

    // 일일 던전
    void ProcessDailyDungeonInfo(uint32_t sessionId);
    void ProcessEnterDailyDungeon(uint32_t sessionId, int32_t dungeonType, int32_t difficulty);
    void ProcessClearDailyDungeon(uint32_t sessionId, int32_t dungeonType, int32_t difficulty);

    // 월드 이벤트
    void ProcessWorldEventInfo(uint32_t sessionId);

    // 업적
    void ProcessAchievementList(uint32_t sessionId);

    // 기타
    void ProcessChangeNickname(uint32_t sessionId, const std::string& newNickname);
    void ProcessChangeProfileIcon(uint32_t sessionId, int32_t newIconId);
    void ProcessManualClick(uint32_t sessionId, int32_t clickCount);
    void ProcessLeaderboard(uint32_t sessionId, int32_t type);

    // 튜토리얼 / 엔딩 / 다이얼로그
    void ProcessTutorialClear(uint32_t sessionId);
    void ProcessEndingReq(uint32_t sessionId);
    void ProcessDialogClear(uint32_t sessionId, int32_t dialogId);

    // cps boost(다이아 -> 크레딧)
    void ProcessCpsBoostList(uint32_t sessionId);
    void ProcessBuyCpsBoost(uint32_t sessionId, int32_t boostId);

   private:
    ThreadSafeQueue<std::unique_ptr<ICommand>>& inputQueue_;
    std::atomic<bool> running_;

    std::unique_ptr<UserManager> userManager_;
    std::unique_ptr<RoomManager> roomManager_;
    std::unique_ptr<CrewManager> crewManager_;

    std::unique_ptr<EconomySystem> economySystem_;
    std::unique_ptr<GrowthSystem> growthSystem_;
    std::unique_ptr<LevelSystem> levelSystem_;
    std::unique_ptr<SocialSystem> socialSystem_;
    std::unique_ptr<MegaCorpSystem> megaCorpSystem_;
    std::unique_ptr<InfamySystem> infamySystem_;
    std::unique_ptr<DailyDungeonSystem> dailyDungeonSystem_;
    std::unique_ptr<WorldEventSystem> worldEventSystem_;
    std::unique_ptr<AchievementSystem> achievementSystem_;
    std::unique_ptr<LeaderboardManager> leaderboardManager_;
};