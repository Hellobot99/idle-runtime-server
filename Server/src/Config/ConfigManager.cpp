#include "Config/ConfigManager.h"

#include <unistd.h>  // for getcwd

#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

ConfigManager& ConfigManager::Instance() {
    static ConfigManager instance;
    return instance;
}

bool ConfigManager::Initialize(const std::string& configPath) {
    // 현재 작업 디렉토리 출력 (디버깅용)
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) != nullptr) {
        std::cout << "[ConfigManager] Current working directory: " << cwd << std::endl;
    }

    // 여러 경로에서 config.ini 찾기
    std::vector<std::string> searchPaths = {
        configPath,                                    // 기본 경로
        std::string(cwd) + "/" + configPath,          // 현재 디렉토리
        std::string(cwd) + "/Server/build/" + configPath,  // /workspaces에서 실행 시
        std::string(cwd) + "/build/" + configPath,    // /workspaces/Server에서 실행 시
    };

    bool loaded = false;
    for (const auto& path : searchPaths) {
        std::cout << "[ConfigManager] Trying: " << path << std::endl;
        if (ParseINI(path)) {
            std::cout << "[ConfigManager] Loaded from: " << path << std::endl;
            loaded = true;
            break;
        }
    }

    if (!loaded) {
        std::cerr << "[ConfigManager] Failed to load config file from any search path" << std::endl;
        std::cerr << "[ConfigManager] Using default values." << std::endl;
        return false;
    }

    // Server
    serverPort_ = static_cast<uint16_t>(GetIntValue("Server", "port", 7777));
    ioThreads_ = GetIntValue("Server", "io_threads", 2);
    logicThreads_ = GetIntValue("Server", "logic_threads", 2);

    // Database
    dbHost_ = GetValue("Database", "host", "db");
    dbPort_ = GetIntValue("Database", "port", 3306);
    dbName_ = GetValue("Database", "database", "game_db");
    dbUser_ = GetValue("Database", "user", "root");
    dbPassword_ = GetValue("Database", "password", "MyHardPassword123!@#");
    dbPoolSize_ = GetIntValue("Database", "pool_size", 10);

    // Redis
    redisHost_ = GetValue("Redis", "host", "redis");
    redisPort_ = GetIntValue("Redis", "port", 6379);

    // Balance.Hardware
    cpuBaseCost_ = static_cast<uint64_t>(GetInt64Value("Balance.Hardware", "cpu_base_cost", 100));
    ramBaseCost_ = static_cast<uint64_t>(GetInt64Value("Balance.Hardware", "ram_base_cost", 500));
    networkBaseCost_ = static_cast<uint64_t>(GetInt64Value("Balance.Hardware", "network_base_cost", 200));
    costMultiplier_ = GetDoubleValue("Balance.Hardware", "cost_multiplier", 1.15);

    // Balance.Efficiency
    cpuEfficiencyCap_ = GetDoubleValue("Balance.Efficiency", "cpu_efficiency_cap", 3.0);
    ramEfficiencyCap_ = GetDoubleValue("Balance.Efficiency", "ram_efficiency_cap", 3.0);
    networkEfficiencyCap_ = GetDoubleValue("Balance.Efficiency", "network_efficiency_cap", 3.0);
    totalMultiplierCap_ = GetDoubleValue("Balance.Efficiency", "total_multiplier_cap", 10.0);

    // Balance.Economy
    maxOfflineSeconds_ = GetInt64Value("Balance.Economy", "max_offline_seconds", 43200);
    baseOfflineEfficiency_ = GetDoubleValue("Balance.Economy", "base_offline_efficiency", 0.5);
    creditsPerExp_ = GetIntValue("Balance.Economy", "credits_per_exp", 100);

    // Balance.Infamy
    formatRequiredLevel_ = static_cast<int32_t>(GetIntValue("Balance.Infamy", "format_required_level", 100));
    formatRequiredStageId_ = static_cast<int32_t>(GetIntValue("Balance.Infamy", "format_required_stage_id", 7050));
    formatBasePoints_ = GetInt64Value("Balance.Infamy", "format_base_points", 10);
    skillCost_ = GetInt64Value("Balance.Infamy", "skill_cost", 1);

    // Balance.MegaCorp
    entryCooldown_ = static_cast<int32_t>(GetIntValue("Balance.MegaCorp", "entry_cooldown", 300));
    bossDpsMultiplier_ = GetDoubleValue("Balance.MegaCorp", "boss_dps_multiplier", 1.0);

    // Balance.DailyDungeon
    maxDailyEntries_ = static_cast<int32_t>(GetIntValue("Balance.DailyDungeon", "max_daily_entries", 3));

    // WorldEvent
    minEventInterval_ = GetIntValue("WorldEvent", "min_event_interval", 60);
    maxEventInterval_ = GetIntValue("WorldEvent", "max_event_interval", 180);

    // Limits
    maxClicksPer5Sec_ = static_cast<int32_t>(GetIntValue("Limits", "max_clicks_per_5sec", 50));
    maxPacketSize_ = static_cast<int32_t>(GetIntValue("Limits", "max_packet_size", 10000));

    std::cout << "[ConfigManager] Configuration loaded successfully." << std::endl;
    std::cout << " - Server Port: " << serverPort_ << std::endl;
    std::cout << " - DB: " << dbHost_ << ":" << dbPort_ << "/" << dbName_ << std::endl;
    std::cout << " - Redis: " << redisHost_ << ":" << redisPort_ << std::endl;

    return true;
}

std::string ConfigManager::GetDBConnectionString() const {
    return "tcp://" + dbHost_ + ":" + std::to_string(dbPort_);
}

bool ConfigManager::ParseINI(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        return false;
    }

    std::string line;
    std::string currentSection;

    while (std::getline(file, line)) {
        // 공백 제거
        line.erase(0, line.find_first_not_of(" \t"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);

        // 주석 또는 빈 줄 무시
        if (line.empty() || line[0] == '#' || line[0] == ';') {
            continue;
        }

        // 섹션 파싱 [SectionName]
        if (line[0] == '[' && line[line.length() - 1] == ']') {
            currentSection = line.substr(1, line.length() - 2);
            continue;
        }

        // 키-값 파싱 key = value
        size_t pos = line.find('=');
        if (pos != std::string::npos) {
            std::string key = line.substr(0, pos);
            std::string value = line.substr(pos + 1);

            // 공백 제거
            key.erase(0, key.find_first_not_of(" \t"));
            key.erase(key.find_last_not_of(" \t") + 1);
            value.erase(0, value.find_first_not_of(" \t"));
            value.erase(value.find_last_not_of(" \t") + 1);

            // 주석 제거 (값 뒤의 # 또는 ;)
            size_t commentPos = value.find_first_of("#;");
            if (commentPos != std::string::npos) {
                value = value.substr(0, commentPos);
                value.erase(value.find_last_not_of(" \t") + 1);
            }

            config_[currentSection][key] = value;
        }
    }

    file.close();
    return true;
}

std::string ConfigManager::GetValue(const std::string& section, const std::string& key,
                                    const std::string& defaultValue) {
    auto sectionIt = config_.find(section);
    if (sectionIt != config_.end()) {
        auto keyIt = sectionIt->second.find(key);
        if (keyIt != sectionIt->second.end()) {
            return keyIt->second;
        }
    }
    return defaultValue;
}

int ConfigManager::GetIntValue(const std::string& section, const std::string& key, int defaultValue) {
    std::string value = GetValue(section, key);
    if (value.empty()) return defaultValue;
    try {
        return std::stoi(value);
    } catch (...) {
        std::cerr << "[ConfigManager] Invalid int value for [" << section << "] " << key << ": " << value << std::endl;
        return defaultValue;
    }
}

int64_t ConfigManager::GetInt64Value(const std::string& section, const std::string& key, int64_t defaultValue) {
    std::string value = GetValue(section, key);
    if (value.empty()) return defaultValue;
    try {
        return std::stoll(value);
    } catch (...) {
        std::cerr << "[ConfigManager] Invalid int64 value for [" << section << "] " << key << ": " << value
                  << std::endl;
        return defaultValue;
    }
}

double ConfigManager::GetDoubleValue(const std::string& section, const std::string& key, double defaultValue) {
    std::string value = GetValue(section, key);
    if (value.empty()) return defaultValue;
    try {
        return std::stod(value);
    } catch (...) {
        std::cerr << "[ConfigManager] Invalid double value for [" << section << "] " << key << ": " << value
                  << std::endl;
        return defaultValue;
    }
}
