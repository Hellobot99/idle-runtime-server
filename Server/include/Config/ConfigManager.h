#pragma once

#include <cstdint>
#include <map>
#include <string>

/**
 * ConfigManager: 서버 설정 관리 (Singleton)
 * config.ini 파일에서 설정을 읽어 메모리에 캐싱
 */
class ConfigManager {
   public:
    static ConfigManager& Instance();

    // 초기화 (config.ini 파일 로드)
    bool Initialize(const std::string& configPath = "Server/build/config.ini");

    // ============================================================
    // Server 설정
    // ============================================================
    uint16_t GetServerPort() const {
        return serverPort_;
    }
    int GetIOThreads() const {
        return ioThreads_;
    }
    int GetLogicThreads() const {
        return logicThreads_;
    }

    // ============================================================
    // Database 설정
    // ============================================================
    std::string GetDBHost() const {
        return dbHost_;
    }
    int GetDBPort() const {
        return dbPort_;
    }
    std::string GetDBName() const {
        return dbName_;
    }
    std::string GetDBUser() const {
        return dbUser_;
    }
    std::string GetDBPassword() const {
        return dbPassword_;
    }
    int GetDBPoolSize() const {
        return dbPoolSize_;
    }

    // DB 연결 문자열 생성 (tcp://host:port)
    std::string GetDBConnectionString() const;

    // ============================================================
    // Redis 설정
    // ============================================================
    std::string GetRedisHost() const {
        return redisHost_;
    }
    int GetRedisPort() const {
        return redisPort_;
    }

    // ============================================================
    // Balance.Hardware 설정
    // ============================================================
    uint64_t GetCPUBaseCost() const {
        return cpuBaseCost_;
    }
    uint64_t GetRAMBaseCost() const {
        return ramBaseCost_;
    }
    uint64_t GetNetworkBaseCost() const {
        return networkBaseCost_;
    }
    double GetCostMultiplier() const {
        return costMultiplier_;
    }

    // ============================================================
    // Balance.Efficiency 설정
    // ============================================================
    double GetCPUEfficiencyCap() const {
        return cpuEfficiencyCap_;
    }
    double GetRAMEfficiencyCap() const {
        return ramEfficiencyCap_;
    }
    double GetNetworkEfficiencyCap() const {
        return networkEfficiencyCap_;
    }
    double GetTotalMultiplierCap() const {
        return totalMultiplierCap_;
    }

    // ============================================================
    // Balance.Economy 설정
    // ============================================================
    int64_t GetMaxOfflineSeconds() const {
        return maxOfflineSeconds_;
    }
    double GetBaseOfflineEfficiency() const {
        return baseOfflineEfficiency_;
    }
    int GetCreditsPerExp() const {
        return creditsPerExp_;
    }

    // ============================================================
    // Balance.Infamy 설정
    // ============================================================
    int32_t GetFormatRequiredLevel() const {
        return formatRequiredLevel_;
    }
    int32_t GetFormatRequiredStageId() const {
        return formatRequiredStageId_;
    }
    int64_t GetFormatBasePoints() const {
        return formatBasePoints_;
    }
    int64_t GetSkillCost() const {
        return skillCost_;
    }

    // ============================================================
    // Balance.MegaCorp 설정
    // ============================================================
    int32_t GetEntryCooldown() const {
        return entryCooldown_;
    }
    double GetBossDPSMultiplier() const {
        return bossDpsMultiplier_;
    }

    // ============================================================
    // Balance.DailyDungeon 설정
    // ============================================================
    int32_t GetMaxDailyEntries() const {
        return maxDailyEntries_;
    }

    // ============================================================
    // WorldEvent 설정
    // ============================================================
    int GetMinEventInterval() const {
        return minEventInterval_;
    }
    int GetMaxEventInterval() const {
        return maxEventInterval_;
    }

    // ============================================================
    // Limits 설정
    // ============================================================
    int32_t GetMaxClicksPer5Sec() const {
        return maxClicksPer5Sec_;
    }
    int32_t GetMaxPacketSize() const {
        return maxPacketSize_;
    }

   private:
    ConfigManager() = default;
    ~ConfigManager() = default;
    ConfigManager(const ConfigManager&) = delete;
    void operator=(const ConfigManager&) = delete;

    // INI 파일 파싱 헬퍼
    bool ParseINI(const std::string& filePath);
    std::string GetValue(const std::string& section, const std::string& key, const std::string& defaultValue = "");
    int GetIntValue(const std::string& section, const std::string& key, int defaultValue = 0);
    int64_t GetInt64Value(const std::string& section, const std::string& key, int64_t defaultValue = 0);
    double GetDoubleValue(const std::string& section, const std::string& key, double defaultValue = 0.0);

   private:
    std::map<std::string, std::map<std::string, std::string>> config_;

    // Server
    uint16_t serverPort_ = 7777;
    int ioThreads_ = 2;
    int logicThreads_ = 2;

    // Database
    std::string dbHost_ = "db";
    int dbPort_ = 3306;
    std::string dbName_ = "game_db";
    std::string dbUser_ = "root";
    std::string dbPassword_ = "MyHardPassword123!@#";
    int dbPoolSize_ = 10;

    // Redis
    std::string redisHost_ = "redis";
    int redisPort_ = 6379;

    // Balance.Hardware
    uint64_t cpuBaseCost_ = 100;
    uint64_t ramBaseCost_ = 500;
    uint64_t networkBaseCost_ = 200;
    double costMultiplier_ = 1.15;

    // Balance.Efficiency
    double cpuEfficiencyCap_ = 3.0;
    double ramEfficiencyCap_ = 3.0;
    double networkEfficiencyCap_ = 3.0;
    double totalMultiplierCap_ = 10.0;

    // Balance.Economy
    int64_t maxOfflineSeconds_ = 43200;
    double baseOfflineEfficiency_ = 0.5;
    int creditsPerExp_ = 100;

    // Balance.Infamy
    int32_t formatRequiredLevel_ = 100;
    int32_t formatRequiredStageId_ = 7050;
    int64_t formatBasePoints_ = 10;
    int64_t skillCost_ = 1;

    // Balance.MegaCorp
    int32_t entryCooldown_ = 300;
    double bossDpsMultiplier_ = 1.0;

    // Balance.DailyDungeon
    int32_t maxDailyEntries_ = 3;

    // WorldEvent
    int minEventInterval_ = 60;
    int maxEventInterval_ = 180;

    // Limits
    int32_t maxClicksPer5Sec_ = 50;
    int32_t maxPacketSize_ = 10000;
};
