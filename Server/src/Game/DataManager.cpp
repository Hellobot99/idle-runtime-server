#include "DataManager.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>

#include "../Utils/ChatFilter.h"

// CSV 라인 파싱 (따옴표 안의 쉼표 처리)
static std::vector<std::string> ParseCSVLine(const std::string& line) {
    std::vector<std::string> result;
    std::string current;
    bool inQuotes = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];

        if (c == '"') {
            inQuotes = !inQuotes;
        } else if (c == ',' && !inQuotes) {
            result.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    result.push_back(current);
    return result;
}

// 문자열에서 쉼표(,) 제거 후 숫자로 변환하는 헬퍼 함수
static int64_t ParsePrice(std::string str) {
    // 따옴표(") 제거
    str.erase(std::remove(str.begin(), str.end(), '\"'), str.end());
    // 쉼표(,) 제거
    str.erase(std::remove(str.begin(), str.end(), ','), str.end());

    try {
        return std::stoll(str);
    } catch (const std::exception& e) {
        std::cerr << "[ParsePrice] Error parsing: " << str << " - " << e.what() << std::endl;
        return 0;
    }
}

DataManager& DataManager::Instance() {
    static DataManager instance;
    return instance;
}

void DataManager::Initialize() {
    LoadHardwareFile("Server/data/cpu.csv", 1);
    LoadHardwareFile("Server/data/ram.csv", 2);
    LoadHardwareFile("Server/data/network.csv", 3);

    LoadMegaCorpFile("Server/data/megacorp.csv");
    LoadToolFile("Server/data/tool.csv");
    LoadExpFile("Server/data/exp.csv");
    LoadSkillTreeFile("Server/data/skilltree.csv");
    LoadAchievementFile("Server/data/achievement.csv");
    LoadWorldEventFile("Server/data/worldevent.csv");
    LoadDailyDungeonFile("Server/data/dailydungeon.csv");
    LoadCpsBoostFile("Server/data/cps_boost.csv");
    LoadDialogFile("Server/data/dialog_unlock.csv");
    ChatFilter::Load("Server/data/slang.csv");

    // 3. 데이터 검증
    if (!Validate()) {
        std::cerr << "[DataManager] CRITICAL: Data validation failed!" << std::endl;
    }
}

bool DataManager::Validate() const {
    bool isValid = true;

    // 1. 하드웨어 이름 검증
    if (hardwareNames_.empty()) {
        std::cerr << "[DataManager] CRITICAL: No hardware names loaded!" << std::endl;
        isValid = false;
    }

    // 2. 메가코프 검증
    if (megaCorps_.empty()) {
        std::cerr << "[DataManager] WARNING: No MegaCorps loaded!" << std::endl;
        isValid = false;
    }

    // 3. 툴 검증
    if (tools_.empty()) {
        std::cerr << "[DataManager] WARNING: No Tools loaded!" << std::endl;
        isValid = false;
    }

    // 4. 경험치 테이블 검증
    if (expTable_.empty()) {
        std::cerr << "[DataManager] CRITICAL: No Exp Table loaded!" << std::endl;
        isValid = false;
    }

    // 5. 스킬 트리 검증
    if (skillTrees_.empty()) {
        std::cerr << "[DataManager] WARNING: No Skill Trees loaded!" << std::endl;
        isValid = false;
    }

    // 6. 업적 검증
    if (achievements_.empty()) {
        std::cerr << "[DataManager] WARNING: No Achievements loaded!" << std::endl;
        isValid = false;
    }

    // 7. 월드 이벤트 검증
    if (worldEvents_.empty()) {
        std::cerr << "[DataManager] WARNING: No World Events loaded!" << std::endl;
        isValid = false;
    }

    // 8. 일일 던전 검증
    if (dailyDungeons_.empty()) {
        std::cerr << "[DataManager] WARNING: No Daily Dungeons loaded!" << std::endl;
        isValid = false;
    }

    // 9. CPS 부스트 검증
    if (cpsBoosts_.empty()) {
        std::cerr << "[DataManager] WARNING: No CPS Boosts loaded!" << std::endl;
        isValid = false;
    }

    return isValid;
}

void DataManager::LoadHardwareFile(const std::string& path, int type) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line);  // 빈 열 스킵
    std::getline(file, line);  // 헤더 스킵

    int lineNum = 2;
    while (std::getline(file, line)) {
        lineNum++;
        if (line.empty() || line.find(',') == std::string::npos) continue;

        std::vector<std::string> row = ParseCSVLine(line);

        if (row.size() >= 3) {
            try {
                int level = std::stoi(row[1]);
                std::string name = row[2];
                hardwareNames_[GetKey(type, level)] = name;
            } catch (const std::exception& e) {
                std::cerr << "[Hardware] Parse Error at line " << lineNum << " (type " << type << "): " << e.what()
                          << std::endl;
                std::cerr << "  Raw line: " << line << std::endl;
            }
        } else {
            std::cerr << "[Hardware] Invalid column count at line " << lineNum << ": expected 3+, got " << row.size()
                      << std::endl;
        }
    }
}

// 메가코프 로딩
void DataManager::LoadMegaCorpFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line);  // 빈 열 스킵
    std::getline(file, line);  // 헤더 스킵 (ID, 이름, 티어...)

    int lineNum = 2;
    while (std::getline(file, line)) {
        lineNum++;
        if (line.empty()) continue;

        // 새로운 CSV 파서 사용 (따옴표 처리)
        std::vector<std::string> row = ParseCSVLine(line);

        // 컬럼: [0]ID, [1]이름, [2]티어, [3]테마, [4]설명, [5]레이어, [6]초당크레딧, [7]체력, [8]보상
        if (row.size() >= 9) {
            try {
                MegaCorpData data;
                data.id = std::stoi(row[0]);
                data.name = row[1];
                data.tier = std::stoi(row[2]);
                data.theme = row[3];
                data.desc = row[4];
                data.layer = std::stoi(row[5]);
                data.creditPerSec = std::stod(row[6]);
                data.maxHp = std::stoll(row[7]);
                data.reward = std::stoll(row[8]);

                megaCorps_[data.id] = data;
            } catch (const std::exception& e) {
                std::cerr << "[MegaCorp] Parse Error at line " << lineNum << ": " << e.what() << std::endl;
                std::cerr << "  Raw line: " << line << std::endl;
            }
        } else {
            std::cerr << "[MegaCorp] Invalid column count at line " << lineNum << ": expected 9, got " << row.size()
                      << std::endl;
        }
    }
}

// 툴 로딩
void DataManager::LoadToolFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line);  // 헤더 스킵

    int lineNum = 2;
    while (std::getline(file, line)) {
        lineNum++;
        if (line.empty()) continue;

        // 새로운 CSV 파서 사용 (따옴표 처리)
        std::vector<std::string> row = ParseCSVLine(line);

        // 컬럼: [0]ID, [1]Name, [2]effectdesc, [3]effect, [4]value, [5]Method, [6]Price, [7]Grade, [8]Description
        if (row.size() >= 9) {
            try {
                ToolData data;
                data.id = std::stoi(row[0]);
                data.name = row[1];
                data.effectDesc = row[2];
                data.effectType = ParseToolEffectType(row[3]);
                data.effectValue = ParseToolEffectValue(row[4]);
                data.method = row[5];
                data.price = ParsePrice(row[6]);
                data.grade = row[7];
                data.desc = row[8];

                if (data.effectType == ToolEffectType::NONE) {
                    std::cerr << "[Tool] Unknown effect type '" << row[3] << "' at line " << lineNum << std::endl;
                }

                tools_[data.id] = data;
            } catch (const std::exception& e) {
                std::cerr << "[Tool] Parse Error at line " << lineNum << ": " << e.what() << std::endl;
                std::cerr << "  Raw line: " << line << std::endl;
            }
        } else {
            std::cerr << "[Tool] Invalid column count at line " << lineNum << ": expected 9, got " << row.size()
                      << std::endl;
        }
    }
}

// 경험치 테이블 로딩
void DataManager::LoadExpFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line);  // 헤더 스킵 (Level,Required_exp,ExpRequired,RewardCredit,UnlockFeature)

    int lineNum = 1;
    while (std::getline(file, line)) {
        lineNum++;
        if (line.empty()) continue;

        // 새로운 CSV 파서 사용 (따옴표 처리)
        std::vector<std::string> row = ParseCSVLine(line);

        // 컬럼: [0]Level, [1]Required_exp, [2]ExpRequired, [3]RewardCredit, [4]UnlockFeature
        if (row.size() >= 4) {
            try {
                ExpData data;
                data.level = std::stoi(row[0]);
                data.requiredExp = std::stoll(row[1]);
                data.totalExp = std::stoll(row[2]);
                data.rewardCredit = std::stoll(row[3]);
                data.unlockFeature = (row.size() >= 5) ? row[4] : "";

                expTable_[data.level] = data;
            } catch (const std::exception& e) {
                std::cerr << "[ExpTable] Parse Error at line " << lineNum << ": " << e.what() << std::endl;
                std::cerr << "  Raw line: " << line << std::endl;
            }
        } else {
            std::cerr << "[ExpTable] Invalid column count at line " << lineNum << ": expected 4+, got " << row.size()
                      << std::endl;
        }
    }
}

const MegaCorpData* DataManager::GetMegaCorp(int id) {
    auto it = megaCorps_.find(id);
    if (it != megaCorps_.end()) return &it->second;
    return nullptr;
}

const ToolData* DataManager::GetTool(int id) {
    auto it = tools_.find(id);
    if (it != tools_.end()) return &it->second;
    return nullptr;
}

const ExpData* DataManager::GetExpData(int level) {
    auto it = expTable_.find(level);
    if (it != expTable_.end()) return &it->second;
    return nullptr;
}

const SkillTreeData* DataManager::GetSkillTree(int id) {
    auto it = skillTrees_.find(id);
    if (it != skillTrees_.end()) return &it->second;
    return nullptr;
}

// ... GetHardwareName, GetKey 등은 기존 유지 ...
std::string DataManager::GetHardwareName(int type, int level) {
    int key = GetKey(type, level);
    auto it = hardwareNames_.find(key);
    if (it != hardwareNames_.end()) return it->second;
    return "Unknown Device";
}

int DataManager::GetKey(int type, int level) {
    return (type * 1000) + level;
}

void DataManager::LoadSkillTreeFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    int lineNum = 0;

    // 헤더 스킵 (첫 줄은 빈 줄일 수 있고, 두 번째 줄은 헤더)
    std::getline(file, line);  // 빈 줄 or 헤더
    std::getline(file, line);  // 헤더 (ID,Name,Effect,Value,Description)

    while (std::getline(file, line)) {
        lineNum++;

        if (line.empty()) continue;

        auto row = ParseCSVLine(line);

        // 최소 6개 컬럼 필요: ID, Name, Effect, Value, Description, Cost
        if (row.size() >= 6) {
            try {
                SkillTreeData data;
                data.id = std::stoi(row[0]);
                data.name = row[1];
                data.effect = row[2];
                data.value = std::stod(row[3]);
                data.desc = row[4];
                data.cost = std::stoll(row[5]);

                skillTrees_[data.id] = data;
            } catch (const std::exception& e) {
                std::cerr << "[SkillTree] Parse error at line " << lineNum << ": " << e.what() << std::endl;
                std::cerr << "[SkillTree] Raw data: " << line << std::endl;
            }
        } else {
            std::cerr << "[SkillTree] Invalid column count at line " << lineNum << ": expected 6, got " << row.size()
                      << std::endl;
        }
    }
}

// 업적 로딩
void DataManager::LoadAchievementFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    std::getline(file,
                 line);  // 헤더 스킵 (ID,Name,Description,EventTrigger,CheckKey,TargetValue,RewardType,RewardValue)

    int lineNum = 1;
    while (std::getline(file, line)) {
        lineNum++;
        if (line.empty()) continue;

        auto row = ParseCSVLine(line);

        // 컬럼: [0]ID, [1]Name, [2]Description, [3]EventTrigger, [4]CheckKey, [5]TargetValue, [6]RewardType,
        // [7]RewardValue
        if (row.size() >= 8) {
            try {
                AchievementData data;
                data.id = std::stoi(row[0]);
                data.name = row[1];
                data.description = row[2];
                data.eventTrigger = row[3];
                data.checkKey = row[4];
                data.targetValue = std::stod(row[5]);
                data.rewardType = row[6];
                data.rewardValue = static_cast<int64_t>(std::stod(row[7]));

                achievements_[data.id] = data;
                achievementsByTrigger_[data.eventTrigger].push_back(data.id);
            } catch (const std::exception& e) {
                std::cerr << "[Achievement] Parse Error at line " << lineNum << ": " << e.what() << std::endl;
                std::cerr << "  Raw line: " << line << std::endl;
            }
        }
    }
}

const AchievementData* DataManager::GetAchievement(int id) {
    auto it = achievements_.find(id);
    if (it != achievements_.end()) return &it->second;
    return nullptr;
}

const std::vector<int>& DataManager::GetAchievementsByTrigger(const std::string& trigger) {
    auto it = achievementsByTrigger_.find(trigger);
    if (it != achievementsByTrigger_.end()) return it->second;
    return emptyAchievementList_;
}

// 월드 이벤트 로딩
void DataManager::LoadWorldEventFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line);  // 헤더 스킵

    int lineNum = 1;
    while (std::getline(file, line)) {
        lineNum++;
        if (line.empty()) continue;

        auto row = ParseCSVLine(line);

        // 컬럼: [0]EventType, [1]Name, [2]Description, [3]CreditMultiplier,
        //        [4]MinDuration, [5]MaxDuration, [6]Weight
        if (row.size() >= 7) {
            try {
                WorldEventData data;
                data.eventType = std::stoi(row[0]);
                data.name = row[1];
                data.description = row[2];
                data.creditMultiplier = std::stod(row[3]);
                data.minDuration = std::stoi(row[4]);
                data.maxDuration = std::stoi(row[5]);
                data.weight = std::stoi(row[6]);

                worldEventIndex_[data.eventType] = worldEvents_.size();
                worldEvents_.push_back(data);
            } catch (const std::exception& e) {
                std::cerr << "[WorldEvent] Parse Error at line " << lineNum << ": " << e.what() << std::endl;
                std::cerr << "  Raw line: " << line << std::endl;
            }
        } else {
            std::cerr << "[WorldEvent] Invalid column count at line " << lineNum << ": expected 7, got " << row.size()
                      << std::endl;
        }
    }
}

const WorldEventData* DataManager::GetWorldEvent(int eventType) {
    auto it = worldEventIndex_.find(eventType);
    if (it != worldEventIndex_.end()) return &worldEvents_[it->second];
    return nullptr;
}

// 일일 던전 로딩
void DataManager::LoadDailyDungeonFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line);  // 헤더 스킵

    int lineNum = 1;
    while (std::getline(file, line)) {
        lineNum++;
        if (line.empty()) continue;

        auto row = ParseCSVLine(line);

        // 컬럼: [0]id, [1]dungeon_type, [2]difficulty, [3]threat_level,
        //        [4]credit_reward, [5]tool_drop_common, [6]rare, [7]hero, [8]legendary
        if (row.size() >= 9) {
            try {
                DailyDungeonData data;
                data.id = std::stoi(row[0]);
                data.dungeonType = std::stoi(row[1]);
                data.difficulty = std::stoi(row[2]);
                data.threatLevel = std::stoll(row[3]);
                data.creditReward = std::stoll(row[4]);
                data.toolDropCommon = std::stoi(row[5]);
                data.toolDropRare = std::stoi(row[6]);
                data.toolDropHero = std::stoi(row[7]);
                data.toolDropLegendary = std::stoi(row[8]);

                int key = data.dungeonType * 10 + data.difficulty;
                dailyDungeons_[key] = data;
            } catch (const std::exception& e) {
                std::cerr << "[DailyDungeon] Parse Error at line " << lineNum << ": " << e.what() << std::endl;
                std::cerr << "  Raw line: " << line << std::endl;
            }
        } else {
            std::cerr << "[DailyDungeon] Invalid column count at line " << lineNum << ": expected 9, got " << row.size()
                      << std::endl;
        }
    }
}

const DailyDungeonData* DataManager::GetDailyDungeon(int32_t dungeonType, int32_t difficulty) {
    int key = dungeonType * 10 + difficulty;
    auto it = dailyDungeons_.find(key);
    if (it != dailyDungeons_.end()) return &it->second;
    return nullptr;
}

// CPS 부스트 로딩
void DataManager::LoadCpsBoostFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line);  // 헤더 스킵

    int lineNum = 1;
    while (std::getline(file, line)) {
        lineNum++;
        if (line.empty()) continue;

        auto row = ParseCSVLine(line);

        // 컬럼: [0]id, [1]label, [2]hours, [3]dia_cost, [4]bonus_percent, [5]description
        if (row.size() >= 6) {
            try {
                CpsBoostData data;
                data.id = std::stoi(row[0]);
                data.label = row[1];
                data.hours = std::stoi(row[2]);
                data.diaCost = std::stoi(row[3]);
                data.bonusPercent = std::stoi(row[4]);
                data.description = row[5];

                cpsBoosts_[data.id] = data;
            } catch (const std::exception& e) {
                std::cerr << "[CpsBoost] Parse Error at line " << lineNum << ": " << e.what() << std::endl;
                std::cerr << "  Raw line: " << line << std::endl;
            }
        } else {
            std::cerr << "[CpsBoost] Invalid column count at line " << lineNum << ": expected 6, got " << row.size()
                      << std::endl;
        }
    }
}

const CpsBoostData* DataManager::GetCpsBoost(int32_t id) {
    auto it = cpsBoosts_.find(id);
    if (it != cpsBoosts_.end()) return &it->second;
    return nullptr;
}

void DataManager::LoadDialogFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[DataManager] Error: " << path << " not found." << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line);  // 빈 첫 행 스킵 (,)
    std::getline(file, line);  // 헤더 스킵 (ID,event_name)

    int lineNum = 2;
    while (std::getline(file, line)) {
        lineNum++;
        if (line.empty()) continue;

        auto row = ParseCSVLine(line);

        // 컬럼: [0]ID, [1]event_name
        if (row.size() >= 2) {
            try {
                DialogData data;
                data.id = std::stoi(row[0]);
                data.eventName = row[1];
                dialogs_[data.id] = data;
            } catch (const std::exception& e) {
                std::cerr << "[Dialog] Parse Error at line " << lineNum << ": " << e.what() << std::endl;
            }
        }
    }
}

const DialogData* DataManager::GetDialog(int32_t id) {
    auto it = dialogs_.find(id);
    if (it != dialogs_.end()) return &it->second;
    return nullptr;
}