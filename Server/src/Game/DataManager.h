#pragma once
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "../Utils/Common.h"

class DataManager {
   public:
    static DataManager& Instance();

    void Initialize();

    // 초기화 검증 (필수 데이터 로딩 확인)
    bool Validate() const;

    // 하드웨어 이름 조회
    std::string GetHardwareName(int type, int level);

    // 메가코프 데이터 조회
    const MegaCorpData* GetMegaCorp(int id);

    // 툴 데이터 조회
    const ToolData* GetTool(int id);

    // 전체 툴 목록 조회 (상점 목록 보낼 때 유용)
    const std::map<int, ToolData>& GetAllTools() {
        return tools_;
    }

    // 경험치 데이터 조회
    const ExpData* GetExpData(int level);

    // 전체 경험치 테이블 조회
    const std::map<int, ExpData>& GetAllExpData() {
        return expTable_;
    }

    // 스킬 트리 데이터 조회
    const SkillTreeData* GetSkillTree(int id);

    // 전체 스킬 트리 조회
    const std::map<int, SkillTreeData>& GetAllSkillTrees() {
        return skillTrees_;
    }

    // 업적 데이터 조회
    const AchievementData* GetAchievement(int id);
    const std::vector<int>& GetAchievementsByTrigger(const std::string& trigger);
    const std::unordered_map<int, AchievementData>& GetAllAchievements() {
        return achievements_;
    }

    // 월드 이벤트 데이터 조회
    const WorldEventData* GetWorldEvent(int eventType);
    const std::vector<WorldEventData>& GetAllWorldEvents() {
        return worldEvents_;
    }

    // 일일 던전 데이터 조회
    const DailyDungeonData* GetDailyDungeon(int32_t dungeonType, int32_t difficulty);

    // CPS 부스트 데이터 조회
    const CpsBoostData* GetCpsBoost(int32_t id);
    const std::map<int, CpsBoostData>& GetAllCpsBoosts() { return cpsBoosts_; }

    // 다이얼로그 언락 데이터 조회
    const DialogData* GetDialog(int32_t id);
    const std::map<int, DialogData>& GetAllDialogs() { return dialogs_; }

   private:
    DataManager() = default;
    ~DataManager() = default;
    DataManager(const DataManager&) = delete;
    void operator=(const DataManager&) = delete;

    // 로딩 함수들
    void LoadHardwareFile(const std::string& path, int type);
    void LoadMegaCorpFile(const std::string& path);
    void LoadToolFile(const std::string& path);
    void LoadExpFile(const std::string& path);
    void LoadSkillTreeFile(const std::string& path);
    void LoadAchievementFile(const std::string& path);
    void LoadWorldEventFile(const std::string& path);
    void LoadDailyDungeonFile(const std::string& path);
    void LoadCpsBoostFile(const std::string& path);
    void LoadDialogFile(const std::string& path);

    int GetKey(int type, int level);

   private:
    // 1. 하드웨어 이름 (단순 맵)
    std::map<int, std::string> hardwareNames_;

    // 2. 메가코프 데이터 (ID -> 데이터)
    std::map<int, MegaCorpData> megaCorps_;

    // 3. 툴 데이터 (ID -> 데이터)
    std::map<int, ToolData> tools_;

    // 4. 경험치 테이블 (Level -> 데이터)
    std::map<int, ExpData> expTable_;

    // 5. 스킬 트리 (ID -> 데이터)
    std::map<int, SkillTreeData> skillTrees_;

    // 6. 업적 데이터 (ID -> 데이터)
    std::unordered_map<int, AchievementData> achievements_;
    // 트리거별 업적 ID 목록 (빠른 조회용)
    std::unordered_map<std::string, std::vector<int>> achievementsByTrigger_;
    static inline const std::vector<int> emptyAchievementList_;

    // 7. 월드 이벤트 데이터
    std::vector<WorldEventData> worldEvents_;
    std::map<int, size_t> worldEventIndex_;  // eventType -> worldEvents_ 인덱스

    // 8. 일일 던전 데이터 (key: dungeonType * 10 + difficulty)
    std::map<int, DailyDungeonData> dailyDungeons_;

    // 9. CPS 부스트 데이터 (ID -> 데이터)
    std::map<int, CpsBoostData> cpsBoosts_;

    // 10. 다이얼로그 언락 데이터 (ID -> 데이터)
    std::map<int, DialogData> dialogs_;
};