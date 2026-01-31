#pragma once

#include <ctime>
#include <memory>

#include "../../Persistence/PersistenceManager.h"
#include "../../Utils/Common.h"
#include "../DataManager.h"
#include "../Object/User.h"

class EconomySystem;
class SocialSystem;

class MegaCorpSystem {
   public:
    MegaCorpSystem() = default;
    ~MegaCorpSystem() = default;

    // EconomySystem 연결 (클리어 보상 지급용)
    void SetEconomySystem(EconomySystem* ecoSystem) {
        economySystem_ = ecoSystem;
    }

    // SocialSystem 연결 (최초 클리어 브로드캐스트용)
    void SetSocialSystem(SocialSystem* socialSystem) {
        socialSystem_ = socialSystem;
    }

    // 스테이지 입장 처리
    // 반환: success, stageId, stageName, bossHp, timeLimit, message
    struct EnterResult {
        bool success = false;
        int32_t stageId = 0;
        std::string stageName;
        int64_t bossHp = 0;
        int32_t timeLimit = 60;  // 기본 60초
        std::string message;
    };
    EnterResult EnterStage(std::shared_ptr<User> user, int32_t stageId);

    // 스테이지 클리어 처리
    // 반환: success, stageId, isFirstClear, rewardCredit, creditPerSec, nextStageId, message
    struct ClearResult {
        bool success = false;
        int32_t stageId = 0;
        bool isFirstClear = false;
        int64_t rewardCredit = 0;
        double creditPerSec = 0.0;
        int32_t nextStageId = 0;
        std::string message;
    };
    ClearResult ClearStage(std::shared_ptr<User> user, int32_t stageId, int64_t damageDealt);

    struct FailResult {
        bool success = false;
        std::string message;
    };
    FailResult FailStage(std::shared_ptr<User> user, int32_t stageId);

    // 메가코프 정보 조회
    struct InfoResult {
        int32_t currentStageId = 7001;
        int32_t maxClearedId = 0;
        double totalCreditPerSec = 0.0;
    };
    InfoResult GetInfo(std::shared_ptr<User> user);

    // DPS 계산 (유저 하드웨어 + 스킬 + 툴 기반)
    int64_t CalculateUserDPS(std::shared_ptr<User> user, const std::string& theme = "", int layer = 0);

    // 보스 실효 HP 계산 (BOSS_MAX_HP_MINUS 툴 적용)
    int64_t GetEffectiveBossHp(std::shared_ptr<User> user, int64_t baseHp);

    // 보스전 제한시간 계산 (BATTLE_BOSS_TIME_ADD 툴 적용)
    int32_t GetEffectiveTimeLimit(std::shared_ptr<User> user);

   private:
    // 클리어 시간 검증 (스피드핵 방지)
    bool ValidateClearTime(std::shared_ptr<User> user, int64_t bossHp, int64_t damageDealt);

    // 다음 스테이지 ID 계산
    int32_t GetNextStageId(int32_t currentId);

    EconomySystem* economySystem_ = nullptr;
    SocialSystem* socialSystem_ = nullptr;

    // 시간 제한 상수 (초)
    static constexpr int32_t TIME_LIMIT_SECONDS = 60;
    // 최소 클리어 시간 (스피드핵 방지, 초)
    static constexpr int32_t MIN_CLEAR_TIME_SECONDS = 0;
};
