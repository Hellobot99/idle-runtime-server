#pragma once
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "../../Gen/Protocol.pb.h"
#include "../../Network/ClientSession.h"
#include "../../Utils/Common.h"

class User : public std::enable_shared_from_this<User> {
   public:
    User(uint64_t playerId, std::string nickname, std::shared_ptr<ClientSession> session)
        : playerId_(playerId), nickname_(nickname), session_(session) {}

    ~User() = default;

    uint64_t GetPlayerId() const {
        return playerId_;
    }
    std::string GetNickname() const {
        return nickname_;
    }

    int32_t GetIconId() const {
        return iconId_;
    }

    void SetNickname(std::string newNickname) {
        nickname_ = newNickname;
    }

    void SetIconId(int32_t newIconId) {
        iconId_ = newIconId;
    }

    void Send(uint16_t id, const google::protobuf::Message& msg) {
        if (auto session = session_.lock()) {
            session->Send(id, msg);
        }
    }

    void Disconnect() {
        if (auto session = session_.lock()) {
            session->Disconnect();
        }
    }

    void SetRoomId(int32_t roomId) {
        roomId_ = roomId;
    }

    int32_t GetRoomId() const {
        return roomId_;
    }

    void SetCrewId(int32_t id) {
        crewId_ = id;
    }

    int32_t GetCrewId() const {
        return crewId_;
    }

    void SetCrewBuffs(double cpsBonus, double creditBonus);
    void ClearCrewBuffs();

    uint64_t GetCredits() const {
        return credits_;
    }
    void SetCredits(uint64_t credits) {
        credits_ = credits;
    }

    bool SpendCredits(uint64_t amount) {
        if (credits_ < amount) return false;
        credits_ -= amount;
        return true;
    }

    // CPS 온디맨드 계산용
    int64_t GetLastCpsCalcTime() const {
        return lastCpsCalcTime_;
    }
    void SetLastCpsCalcTime(int64_t time) {
        lastCpsCalcTime_ = time;
    }

    // 실시간 크레딧 계산 (경과 시간 기반 CPS 적용)
    uint64_t GetCurrentCredits() const;

    // CPS 계산 (EconomySystem 로직 활용)
    double CalculateCPS() const;

    int32_t GetCpuLevel() const {
        return cpuLevel_;
    }
    void SetCpuLevel(int32_t level) {
        cpuLevel_ = level;
    }

    int32_t GetRamLevel() const {
        return ramLevel_;
    }
    void SetRamLevel(int32_t level) {
        ramLevel_ = level;
    }

    int32_t GetNetworkLevel() const {
        return networkLevel_;
    }
    void SetNetworkLevel(int32_t level) {
        networkLevel_ = level;
    }

    // 레벨 및 경험치
    int32_t GetLevel() const {
        return level_;
    }
    void SetLevel(int32_t level) {
        level_ = level;
    }

    int64_t GetExp() const {
        return exp_;
    }
    void SetExp(int64_t exp) {
        exp_ = exp;
    }

    void AddExp(int64_t amount) {
        exp_ += amount;
    }

    int64_t GetDia() const {
        return dia_;
    }
    void SetDia(int64_t dia) {
        dia_ = dia;
    }

    // 누적 경험치 (크레딧 100당 경험치 1 지급용)
    double GetPendingExp() const {
        return pendingExp_;
    }
    void AddPendingExp(double amount) {
        pendingExp_ += amount;
    }
    void SetPendingExp(double amount) {
        pendingExp_ = amount;
    }

    // 스킬 관리
    void AddSkill(int skillId) {
        skills_.insert(skillId);
    }

    bool HasSkill(int skillId) const {
        return skills_.find(skillId) != skills_.end();
    }

    const std::set<int>& GetSkills() const {
        return skills_;
    }

    // 스킬 효과 계산 (CPU, RAM, NET에 대해 ADD와 MUL 합산)
    struct SkillBonus {
        double cpuAdd = 0.0;
        double cpuMul = 0.0;
        double ramAdd = 0.0;
        double ramMul = 0.0;
        double netAdd = 0.0;
        double netMul = 0.0;
        double creditMul = 0.0;
        double bossDmg = 0.0;
        double shopDiscount = 0.0;
    };

    SkillBonus CalculateSkillBonus() const;

    // ===== 툴 시스템 =====
    // 보유 툴 관리
    void AddOwnedTool(int toolId) {
        ownedTools_.insert(toolId);
    }
    bool HasTool(int toolId) const {
        return ownedTools_.count(toolId) > 0;
    }
    const std::set<int>& GetOwnedTools() const {
        return ownedTools_;
    }

    // 장착 툴 관리
    bool EquipTool(int toolId);
    bool UnequipTool(int toolId);
    const std::vector<int>& GetEquippedTools() const {
        return equippedTools_;
    }
    void UnequipAllTool();
    int GetMaxToolSlots() const;  // 레벨 기반 + 툴 보너스

    // 툴 효과 합산 (장착된 툴 기준)
    struct ToolBonus {
        // 클릭
        double clickDmgPer = 0.0;   // 수동 클릭 데미지 %
        double autoClickCps = 0.0;  // 초당 자동 클릭 수

        // 하드웨어 효율
        double hwCpuEff = 0.0;  // CPU 성능 %
        double hwRamEff = 0.0;  // RAM 성능 %
        double hwNetEff = 0.0;  // Network 성능 %

        // 하드웨어 레벨 보너스
        int hwCpuLevelAdd = 0;
        int hwRamLevelAdd = 0;
        int hwNetLevelAdd = 0;

        // 데미지
        double dmgPer = 0.0;             // 전체 데미지 %
        double dmgBossPer = 0.0;         // 보스 데미지 %
        double dmgSectorBio = 0.0;       // 바이오 섹터 %
        double dmgSectorFinance = 0.0;   // 금융 섹터 %
        double dmgSectorMilitary = 0.0;  // 군사 섹터 %
        double dmgSectorIndustry = 0.0;  // 공업 섹터 %
        double dmgSectorAll = 0.0;       // 모든 섹터 %

        // 수입
        double incomeCreditPer = 0.0;  // 크레딧 획득량 %
        double incomeExpPer = 0.0;     // 경험치 획득량 %

        // 보상
        double rewardOffline = 0.0;     // 오프라인 보상 %
        double rewardBossCredit = 0.0;  // 보스 처치 크레딧 %

        // 보스전 특수
        double bossTimeAdd = 0.0;  // 보스전 시간 +N초
        double bossHpMinus = 0.0;  // 보스 체력 -N%

        // 유틸리티
        int toolSlotAdd = 0;        // 툴 슬롯 +N
        double synergyBoost = 0.0;  // 다른 툴 효과 %
        double statAllBoost = 0.0;  // 모든 능력치 %
    };

    ToolBonus CalculateToolBonus() const;

    // 특정 섹터에 대한 총 데미지 배율 (툴 보너스 기반)
    double GetSectorDamageMultiplier(const std::string& theme) const;

    // 위협도 계산 (하드웨어 + 툴 + 경험치 종합)
    int64_t CalculateThreatLevel() const;

    // ===== 메가코프 관련 =====
    int32_t GetCurrentStageId() const {
        return megaCorpCurrentStageId_;
    }
    void SetCurrentStageId(int32_t id) {
        megaCorpCurrentStageId_ = id;
    }

    int32_t GetMaxClearedId() const {
        return megaCorpMaxClearedId_;
    }
    void SetMaxClearedId(int32_t id) {
        megaCorpMaxClearedId_ = id;
    }

    int64_t GetMegaCorpEntryTime() const {
        return megaCorpEntryTime_;
    }
    void SetMegaCorpEntryTime(int64_t time) {
        megaCorpEntryTime_ = time;
    }

    double GetTotalCreditPerSec() const {
        return megaCorpTotalCreditPerSec_;
    }
    void SetTotalCreditPerSec(double cps) {
        megaCorpTotalCreditPerSec_ = cps;
    }
    void AddCreditPerSec(double cps) {
        megaCorpTotalCreditPerSec_ += cps;
    }

    int64_t GetLastRewardTime() const {
        return megaCorpLastRewardTime_;
    }
    void SetLastRewardTime(int64_t time) {
        megaCorpLastRewardTime_ = time;
    }

    // ===== 일일 던전 =====
    int32_t GetDailyCreditClears() const {
        return dailyCreditClears_;
    }
    int32_t GetDailyToolClears() const {
        return dailyToolClears_;
    }
    void SetDailyCreditClears(int32_t count) {
        dailyCreditClears_ = count;
    }
    void SetDailyToolClears(int32_t count) {
        dailyToolClears_ = count;
    }
    void AddDailyCreditClear() {
        dailyCreditClears_++;
    }
    void AddDailyToolClear() {
        dailyToolClears_++;
    }

    const std::string& GetLastDungeonDate() const {
        return lastDungeonDate_;
    }
    void SetLastDungeonDate(const std::string& date) {
        lastDungeonDate_ = date;
    }

    bool IsInDailyDungeon() const {
        return inDailyDungeon_;
    }
    void SetInDailyDungeon(bool val) {
        inDailyDungeon_ = val;
    }
    int32_t GetDailyDungeonType() const {
        return dailyDungeonType_;
    }
    void SetDailyDungeonType(int32_t type) {
        dailyDungeonType_ = type;
    }
    int32_t GetDailyDungeonDifficulty() const {
        return dailyDungeonDifficulty_;
    }
    void SetDailyDungeonDifficulty(int32_t diff) {
        dailyDungeonDifficulty_ = diff;
    }

    // ===== 업적 시스템 =====
    int64_t GetCounter(const std::string& key) const {
        auto it = counters_.find(key);
        return (it != counters_.end()) ? it->second : 0;
    }
    void SetCounter(const std::string& key, int64_t val) {
        counters_[key] = val;
    }
    void AddCounter(const std::string& key, int64_t delta) {
        counters_[key] += delta;
    }
    const std::unordered_map<std::string, int64_t>& GetCounters() const {
        return counters_;
    }

    bool IsDialogUnlocked(int32_t dialogId) const {
        return GetCounter("DIALOG_" + std::to_string(dialogId)) > 0;
    }
    void UnlockDialog(int32_t dialogId) {
        SetCounter("DIALOG_" + std::to_string(dialogId), 1);
    }

    // 튜토리얼 완료 여부: level > 0 이고 tutorial 다이얼로그(9001) 해제됨
    bool IsTutorialComplete() const {
        return GetLevel() > 0 && IsDialogUnlocked(9001);
    }

    bool IsAchievementCompleted(int id) const {
        return completedAchievements_.count(id) > 0;
    }
    void AddCompletedAchievement(int id) {
        completedAchievements_.insert(id);
    }
    const std::set<int>& GetCompletedAchievements() const {
        return completedAchievements_;
    }

    // ===== 악명 시스템 =====
    int32_t GetInfamyLevel() const {
        return infamyLevel_;
    }
    void SetInfamyLevel(int32_t level) {
        infamyLevel_ = level;
    }

    int64_t GetInfamyPoints() const {
        return infamyPoints_;
    }
    void SetInfamyPoints(int64_t points) {
        infamyPoints_ = points;
    }
    void AddInfamyPoints(int64_t points) {
        infamyPoints_ += points;
    }

    // ===== 게임 진입 상태 =====
    bool IsGameEntered() const {
        return gameEntered_;
    }
    void SetGameEntered(bool entered) {
        gameEntered_ = entered;
    }

    // ===== 오프라인 보상 =====
    int64_t GetLastLogoutTime() const {
        return lastLogoutTime_;
    }
    void SetLastLogoutTime(int64_t time) {
        lastLogoutTime_ = time;
    }

   private:
    uint64_t playerId_;
    std::string nickname_;
    int32_t iconId_;
    uint64_t credits_ = 100000;
    int32_t dia_ = 0;
    int32_t cpuLevel_ = 1;
    int32_t ramLevel_ = 1;
    int32_t networkLevel_ = 1;
    int64_t lastCpsCalcTime_ = 0;  // CPS 마지막 계산 시각 (milliseconds)

    int32_t level_ = 1;
    int64_t exp_ = 0;
    double pendingExp_ = 0.0;  // 누적 경험치 (100 도달 시 1 exp 지급)

    int32_t roomId_ = 0;
    int32_t crewId_ = 0;
    double crewCpsBonus_ = 0.0;     // 크루 레벨 기반 CPS 보너스 (예: 0.09 = +9%)
    double crewCreditBonus_ = 0.0;  // 크루 레벨 기반 크레딧 보너스

    // 보유 스킬 목록
    std::set<int> skills_;

    // 툴 시스템
    std::set<int> ownedTools_;                 // 보유 툴 ID 목록
    std::vector<int> equippedTools_;           // 장착 중인 툴 ID 목록 (슬롯 순서)
    static constexpr int BASE_TOOL_SLOTS = 3;  // 기본 툴 슬롯 수

    // 일일 던전
    int32_t dailyCreditClears_ = 0;
    int32_t dailyToolClears_ = 0;
    std::string lastDungeonDate_;  // YYYY-MM-DD (KST)
    bool inDailyDungeon_ = false;
    int32_t dailyDungeonType_ = 0;
    int32_t dailyDungeonDifficulty_ = 0;

    // 악명 시스템
    int32_t infamyLevel_ = 0;
    int64_t infamyPoints_ = 0;

    // 업적 시스템
    std::set<int> completedAchievements_;
    std::unordered_map<std::string, int64_t> counters_;

    // 게임 진입 상태
    bool gameEntered_ = false;

    // 오프라인 보상
    int64_t lastLogoutTime_ = 0;  // Unix timestamp (초)

    // 메가코프 진행 정보
    int32_t megaCorpCurrentStageId_ = 7001;   // 현재 도전 가능한 스테이지
    int32_t megaCorpMaxClearedId_ = 0;        // 최고 클리어 스테이지
    int64_t megaCorpEntryTime_ = 0;           // 입장 시간 (0 = 미입장)
    double megaCorpTotalCreditPerSec_ = 0.0;  // 점령 보상 합계
    int64_t megaCorpLastRewardTime_ = 0;      // 마지막 점령 보상 수령 시간

    std::weak_ptr<ClientSession> session_;
};