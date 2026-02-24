#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "../Gen/Protocol.pb.h"  // [필수] Protocol::ChatType 사용을 위해 추가
#include "../Utils/Common.h"     // PlayerData 구조체 사용을 위해 추가

class GameLogic;

class ICommand {
   public:
    virtual ~ICommand() = default;
    virtual void Execute(GameLogic& logic) = 0;
};

// =============================================================
// [1] 인증 / 접속 관련
// =============================================================

class LoginSuccessCommand : public ICommand {
   public:
    LoginSuccessCommand(uint32_t sessionId, uint64_t playerId, std::string nickname, int32_t crewId)
        : sessionId_(sessionId), playerId_(playerId), nickname_(nickname), crewId_(crewId) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    uint64_t playerId_;
    std::string nickname_;
    int32_t crewId_;
};

class LogoutCommand : public ICommand {
   public:
    LogoutCommand(uint32_t sessionId, std::string username) : sessionId_(sessionId), username_(std::move(username)) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    std::string username_;
};

class EnterGameLoadedCommand : public ICommand {
   public:
    // PlayerData 구조체는 UserDAO.h나 Common.h에 정의되어 있다고 가정
    EnterGameLoadedCommand(uint32_t sessionId, const PlayerData& data) : sessionId_(sessionId), data_(data) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    PlayerData data_;
};

// =============================================================
// [2] 룸(Room) 관련
// =============================================================

class CreateRoomCommand : public ICommand {
   public:
    CreateRoomCommand(uint32_t sessionId, std::string title, std::string password = "", int32_t max_user_count = 20)
        : sessionId_(sessionId), title_(title), password_(password), maxUserCount_(max_user_count) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    std::string title_;
    std::string password_;
    int32_t maxUserCount_;
};

class RoomListCommand : public ICommand {
   public:
    RoomListCommand(uint32_t sessionId) : sessionId_(sessionId) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

class EnterRoomCommand : public ICommand {
   public:
    EnterRoomCommand(uint32_t sessionId, int32_t roomId, std::string password = "")
        : sessionId_(sessionId), roomId_(roomId), password_(password) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t roomId_;
    std::string password_;
};

class LeaveRoomCommand : public ICommand {
   public:
    LeaveRoomCommand(uint32_t sessionId) : sessionId_(sessionId) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// =============================================================
// [3] 채팅 관련 (통합)
// =============================================================

class ChatCommand : public ICommand {
   public:
    // 일반, 전체, 길드 채팅 모두 여기서 처리 (type으로 구분)
    ChatCommand(uint32_t sessionId, std::string message, Protocol::ChatType type, uint64_t targetUid)
        : sessionId_(sessionId), message_(message), type_(type), targetUid_(targetUid) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    std::string message_;
    Protocol::ChatType type_;
    uint64_t targetUid_;
};

class WhisperCommand : public ICommand {
   public:
    WhisperCommand(uint32_t sessionId, std::string targetNick, std::string message)
        : sessionId_(sessionId), targetNick_(targetNick), message_(message) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    std::string targetNick_;
    std::string message_;
};

// =============================================================
// [4] 크루(길드) 관련 (신규 추가)
// =============================================================

// 1. 크루 생성 (notice 추가됨)
class CreateCrewCommand : public ICommand {
   public:
    CreateCrewCommand(uint32_t sessionId, std::string name, std::string notice)
        : sessionId_(sessionId), name_(name), notice_(notice) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    std::string name_;
    std::string notice_;
};

// 2. 크루 목록 조회
class CrewListCommand : public ICommand {
   public:
    CrewListCommand(uint32_t sessionId, std::string keyword) : sessionId_(sessionId), keyword_(keyword) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    std::string keyword_;
};

// 3. 가입 신청 (이름 변경: JoinCrew -> JoinCrewReq)
class JoinCrewReqCommand : public ICommand {
   public:
    JoinCrewReqCommand(uint32_t sessionId, int32_t crewId) : sessionId_(sessionId), crewId_(crewId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t crewId_;
};

// 4. 가입 승인/거절
class JoinCrewAcceptCommand : public ICommand {
   public:
    JoinCrewAcceptCommand(uint32_t sessionId, uint64_t targetUid, bool isAccept)
        : sessionId_(sessionId), targetUid_(targetUid), isAccept_(isAccept) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    uint64_t targetUid_;
    bool isAccept_;
};

// 5. 멤버 목록 조회
class CrewMemberListCommand : public ICommand {
   public:
    CrewMemberListCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// 6. 멤버 추방
class KickCrewMemberCommand : public ICommand {
   public:
    KickCrewMemberCommand(uint32_t sessionId, uint64_t targetUid) : sessionId_(sessionId), targetUid_(targetUid) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    uint64_t targetUid_;
};

// 7. 탈퇴
class LeaveCrewCommand : public ICommand {
   public:
    LeaveCrewCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// 8. 크루 기부
class CrewDonateCommand : public ICommand {
   public:
    CrewDonateCommand(uint32_t sessionId, int64_t amount) : sessionId_(sessionId), amount_(amount) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int64_t amount_;
};

// 9. 크루 상세 정보 조회
class CrewInfoCommand : public ICommand {
   public:
    CrewInfoCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// 10. 크루 랭킹
class CrewRankingCommand : public ICommand {
   public:
    CrewRankingCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// 11. 크루 공지 수정
class UpdateCrewNoticeCommand : public ICommand {
   public:
    UpdateCrewNoticeCommand(uint32_t sessionId, std::string notice) : sessionId_(sessionId), notice_(notice) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    std::string notice_;
};

// 12. 크루 역할 변경
class CrewPendingListCommand : public ICommand {
   public:
    CrewPendingListCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// 13. 크루 역할 변경
class ChangeCrewRoleCommand : public ICommand {
   public:
    ChangeCrewRoleCommand(uint32_t sessionId, uint64_t targetUid, int32_t newRole)
        : sessionId_(sessionId), targetUid_(targetUid), newRole_(newRole) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    uint64_t targetUid_;
    int32_t newRole_;
};

// =============================================================
// [5] 성장 시스템
// =============================================================

class UpgradeHardwareCommand : public ICommand {
   public:
    UpgradeHardwareCommand(uint32_t sessionId, int32_t type) : sessionId_(sessionId), type_(type) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t type_;
};

// =============================================================
// [6] 툴 시스템
// =============================================================

// 1. 보유 툴 목록 조회
class ToolListCommand : public ICommand {
   public:
    ToolListCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// 2. 툴 구매
class BuyToolCommand : public ICommand {
   public:
    BuyToolCommand(uint32_t sessionId, int32_t toolId) : sessionId_(sessionId), toolId_(toolId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t toolId_;
};

// 3. 툴 장착
class EquipToolCommand : public ICommand {
   public:
    EquipToolCommand(uint32_t sessionId, int32_t toolId) : sessionId_(sessionId), toolId_(toolId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t toolId_;
};

// 4. 툴 장착 해제
class UnequipToolCommand : public ICommand {
   public:
    UnequipToolCommand(uint32_t sessionId, int32_t toolId) : sessionId_(sessionId), toolId_(toolId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t toolId_;
};

// =============================================================
// [7] 메가코프 시스템
// =============================================================

// 1. 메가코프 입장
class EnterMegaCorpCommand : public ICommand {
   public:
    EnterMegaCorpCommand(uint32_t sessionId, int32_t stageId) : sessionId_(sessionId), stageId_(stageId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t stageId_;
};

// 2. 메가코프 클리어
class ClearMegaCorpCommand : public ICommand {
   public:
    ClearMegaCorpCommand(uint32_t sessionId, int32_t stageId, int64_t damageDealt)
        : sessionId_(sessionId), stageId_(stageId), damageDealt_(damageDealt) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t stageId_;
    int64_t damageDealt_;
};

// 3. 메가코프 실패/중단
class FailMegaCorpCommand : public ICommand {
   public:
    FailMegaCorpCommand(uint32_t sessionId, int32_t stageId) : sessionId_(sessionId), stageId_(stageId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t stageId_;
};

// 4. 메가코프 정보 조회
class MegaCorpInfoCommand : public ICommand {
   public:
    MegaCorpInfoCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// =============================================================
// [8] 악명 시스템 (신분 세탁)
// =============================================================

// 1. 신분 세탁 (포맷)
class FormatCommand : public ICommand {
   public:
    FormatCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// 2. 악명 스킬 구매
class BuySkillCommand : public ICommand {
   public:
    BuySkillCommand(uint32_t sessionId, int32_t skillId) : sessionId_(sessionId), skillId_(skillId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t skillId_;
};

// =============================================================
// [9] 일일 던전 시스템
// =============================================================

// 1. 던전 정보 조회
class DailyDungeonInfoCommand : public ICommand {
   public:
    DailyDungeonInfoCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// 2. 던전 입장
class EnterDailyDungeonCommand : public ICommand {
   public:
    EnterDailyDungeonCommand(uint32_t sessionId, int32_t dungeonType, int32_t difficulty)
        : sessionId_(sessionId), dungeonType_(dungeonType), difficulty_(difficulty) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t dungeonType_;
    int32_t difficulty_;
};

// 3. 던전 클리어
class ClearDailyDungeonCommand : public ICommand {
   public:
    ClearDailyDungeonCommand(uint32_t sessionId, int32_t dungeonType, int32_t difficulty)
        : sessionId_(sessionId), dungeonType_(dungeonType), difficulty_(difficulty) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t dungeonType_;
    int32_t difficulty_;
};

// =============================================================
// [10] 월드 이벤트 시스템
// =============================================================

// 1. 활성 이벤트 조회
class WorldEventInfoCommand : public ICommand {
   public:
    WorldEventInfoCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

// =============================================================
// [11] 업적 시스템
// =============================================================

class AchievementListCommand : public ICommand {
   public:
    AchievementListCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

class ChangeNicknameCommand : public ICommand {
   public:
    ChangeNicknameCommand(uint32_t sessionId, std::string newNickname)
        : sessionId_(sessionId), newNickname_(std::move(newNickname)) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    std::string newNickname_;
};

class ChangeProfileIconCommand : public ICommand {
   public:
    ChangeProfileIconCommand(uint32_t sessionId, int32_t newIconId)
        : sessionId_(sessionId), newIconId_(std::move(newIconId)) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t newIconId_;
};

// =============================================================
// [12] 수동 클릭 시스템
// =============================================================

// =============================================================
// [13] 리더보드 시스템
// =============================================================

class LeaderboardCommand : public ICommand {
   public:
    LeaderboardCommand(uint32_t sessionId, int32_t type) : sessionId_(sessionId), type_(type) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t type_;
};

// =============================================================
// [12] 수동 클릭 시스템 (기존)
// =============================================================

class ManualClickCommand : public ICommand {
   public:
    ManualClickCommand(uint32_t sessionId, int32_t clickCount) : sessionId_(sessionId), clickCount_(clickCount) {}

    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t clickCount_;
};

// =============================================================
// [14] 튜토리얼 / 엔딩
// =============================================================

class TutorialClearCommand : public ICommand {
   public:
    TutorialClearCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

class EndingReqCommand : public ICommand {
   public:
    EndingReqCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

class DialogClearCommand : public ICommand {
   public:
    DialogClearCommand(uint32_t sessionId, int32_t dialogId)
        : sessionId_(sessionId), dialogId_(dialogId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t dialogId_;
};

// CPS boost

class CpsBoostListCommand : public ICommand {
   public:
    CpsBoostListCommand(uint32_t sessionId) : sessionId_(sessionId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
};

class BuyCpsBoostCommand : public ICommand {
   public:
    BuyCpsBoostCommand(uint32_t sessionId, int32_t boostId) : sessionId_(sessionId), boostId_(boostId) {}
    void Execute(GameLogic& logic) override;

   private:
    uint32_t sessionId_;
    int32_t boostId_;
};