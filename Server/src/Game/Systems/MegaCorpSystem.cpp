#include "MegaCorpSystem.h"

#include <iostream>

#include "EconomySystem.h"
#include "SocialSystem.h"

MegaCorpSystem::EnterResult MegaCorpSystem::EnterStage(std::shared_ptr<User> user, int32_t stageId) {
    EnterResult result;

    if (!user) {
        result.message = "Invalid user";
        return result;
    }

    // 1. 스테이지 데이터 조회
    const MegaCorpData* stageData = DataManager::Instance().GetMegaCorp(stageId);
    if (!stageData) {
        result.message = "Stage not found";
        return result;
    }

    // 2. 입장 가능 여부 확인 (현재 스테이지 ID와 일치하는지)
    int32_t currentStageId = user->GetCurrentStageId();
    if (stageId != currentStageId) {
        result.message = "Cannot enter this stage. Current stage: " + std::to_string(currentStageId);
        return result;
    }

    // 3. 이미 입장 중인지 확인
    if (user->GetMegaCorpEntryTime() > 0) {
        result.message = "Already in a stage";
        return result;
    }

    // 4. 입장 시간 기록
    int64_t now = std::time(nullptr);
    user->SetMegaCorpEntryTime(now);

    // DB에 입장 시간 저장
    PersistenceManager::Instance().SaveMegaCorpEntryTime(user->GetPlayerId(), now);

    // 5. 결과 구성 (툴 효과 반영: 보스 HP 감소, 시간 연장)
    result.success = true;
    result.stageId = stageId;
    result.stageName = stageData->name;
    result.bossHp = GetEffectiveBossHp(user, stageData->maxHp);
    result.timeLimit = GetEffectiveTimeLimit(user);
    result.message = "Stage entered successfully";

    std::cout << "[MegaCorp] User " << user->GetNickname() << " entered stage " << stageId << " (" << stageData->name
              << ")" << std::endl;

    return result;
}

MegaCorpSystem::ClearResult MegaCorpSystem::ClearStage(std::shared_ptr<User> user, int32_t stageId,
                                                        int64_t damageDealt) {
    ClearResult result;

    if (!user) {
        result.message = "Invalid user";
        return result;
    }

    // 1. 스테이지 데이터 조회
    const MegaCorpData* stageData = DataManager::Instance().GetMegaCorp(stageId);
    if (!stageData) {
        result.message = "Stage not found";
        return result;
    }

    // 2. 현재 도전 중인 스테이지인지 확인
    int32_t currentStageId = user->GetCurrentStageId();
    if (stageId != currentStageId) {
        result.message = "Not the current stage";
        return result;
    }

    // 3. 입장 시간 확인
    int64_t entryTime = user->GetMegaCorpEntryTime();
    if (entryTime <= 0) {
        result.message = "Stage not entered";
        return result;
    }

    // 4. 클리어 시간 검증 (스피드핵 방지)
    int64_t now = std::time(nullptr);
    int64_t elapsedTime = now - entryTime;

    if (elapsedTime < MIN_CLEAR_TIME_SECONDS) {
        result.message = "Clear too fast. Suspicious activity detected.";
        std::cerr << "[MegaCorp] SUSPICIOUS: User " << user->GetNickname() << " cleared stage " << stageId << " in "
                  << elapsedTime << " seconds" << std::endl;
        return result;
    }

    int32_t effectiveTimeLimit = GetEffectiveTimeLimit(user);
    if (elapsedTime > effectiveTimeLimit) {
        // 시간 초과 - 입장 시간 초기화하고 실패 반환
        user->SetMegaCorpEntryTime(0);
        result.message = "Time limit exceeded";
        return result;
    }

    // 5. DPS 검증: 유저 DPS * 경과시간 >= 보스 HP (테마별 데미지 적용)
    int64_t userDPS = CalculateUserDPS(user, stageData->theme, stageData->layer);
    int64_t maxPossibleDamage = userDPS * elapsedTime;

    if (damageDealt > maxPossibleDamage * 1.1) {  // 10% 여유 허용
        result.message = "Damage exceeds possible amount. Suspicious activity.";
        std::cerr << "[MegaCorp] SUSPICIOUS: User " << user->GetNickname() << " dealt " << damageDealt
                  << " damage but max possible is " << maxPossibleDamage << std::endl;
        return result;
    }

    // 6. 실제 클리어 가능 여부 확인 (보스 HP에 툴 효과 반영)
    int64_t effectiveBossHp = GetEffectiveBossHp(user, stageData->maxHp);
    if (damageDealt < effectiveBossHp) {
        result.message = "Not enough damage to clear";
        return result;
    }

    // 7. 최초 클리어 여부 확인
    int32_t maxClearedId = user->GetMaxClearedId();
    bool isFirstClear = (stageId > maxClearedId);

    // 8. 다음 스테이지 ID 계산
    int32_t nextStageId = GetNextStageId(stageId);

    // 9. 유저 상태 업데이트
    user->SetMegaCorpEntryTime(0);  // 입장 시간 초기화
    user->SetCurrentStageId(nextStageId);

    if (isFirstClear) {
        user->SetMaxClearedId(stageId);
        user->AddCreditPerSec(stageData->creditPerSec);
    }

    // 10. DB 저장
    PersistenceManager::Instance().SaveMegaCorpClear(user->GetPlayerId(), stageId, nextStageId,
                                                      isFirstClear ? stageData->creditPerSec : 0.0);

    // 11. 보상 지급 (REWARD_BOSS_CREDIT_PER 툴 효과 적용)
    int64_t rewardCredit = 0;
    if (isFirstClear) {
        rewardCredit = stageData->reward;

        // 보스 처치 크레딧 보너스 적용
        User::ToolBonus toolBonus = user->CalculateToolBonus();
        if (toolBonus.rewardBossCredit > 0.0) {
            rewardCredit = static_cast<int64_t>(rewardCredit * (1.0 + toolBonus.rewardBossCredit));
        }

        if (economySystem_) {
            economySystem_->EarnMoney(user, rewardCredit);
        } else {
            // EconomySystem 없으면 직접 지급
            user->SetCredits(user->GetCredits() + rewardCredit);
            PersistenceManager::Instance().SaveUserCredits(user->GetPlayerId(), user->GetCredits());
        }
    }

    // 12. 결과 구성
    result.success = true;
    result.stageId = stageId;
    result.isFirstClear = isFirstClear;
    result.rewardCredit = rewardCredit;
    result.creditPerSec = stageData->creditPerSec;
    result.nextStageId = nextStageId;
    result.message = isFirstClear ? "First clear! Bonus reward earned." : "Stage cleared.";

    std::cout << "[MegaCorp] User " << user->GetNickname() << " cleared stage " << stageId
              << (isFirstClear ? " (First Clear!)" : "") << " -> Next: " << nextStageId << std::endl;

    // 13. 최초 클리어 시 글로벌 브로드캐스트
    if (isFirstClear && socialSystem_) {
        socialSystem_->BroadcastFirstClear(user, stageData->name);
    }

    return result;
}

MegaCorpSystem::InfoResult MegaCorpSystem::GetInfo(std::shared_ptr<User> user) {
    InfoResult result;

    if (!user) {
        return result;
    }

    result.currentStageId = user->GetCurrentStageId();
    result.maxClearedId = user->GetMaxClearedId();
    result.totalCreditPerSec = user->GetTotalCreditPerSec();

    return result;
}

int64_t MegaCorpSystem::CalculateUserDPS(std::shared_ptr<User> user, const std::string& theme, int layer) {
    if (!user) return 0;

    // 스킬 보너스 계산
    User::SkillBonus skillBonus = user->CalculateSkillBonus();

    // 툴 보너스 계산
    User::ToolBonus toolBonus = user->CalculateToolBonus();

    // CPU 기반 기본 공격력 (툴 레벨 보너스 적용)
    int32_t cpuLevel = user->GetCpuLevel() + toolBonus.hwCpuLevelAdd;
    if (cpuLevel < 1) cpuLevel = 1;
    double baseDamage = 100.0 * cpuLevel * 1.2;

    // Final = (Base + ADD) * (1.0 + MUL) * (1.0 + 툴 HW효율)
    double finalDamage = (baseDamage + skillBonus.cpuAdd) * (1.0 + skillBonus.cpuMul) * (1.0 + toolBonus.hwCpuEff);

    // RAM 기반 공격 횟수 배율 (툴 레벨 보너스 적용)
    int32_t ramLevel = user->GetRamLevel() + toolBonus.hwRamLevelAdd;
    if (ramLevel < 1) ramLevel = 1;
    double baseMultiplier = 1.0 + (ramLevel * 0.1);
    double finalMultiplier = (baseMultiplier + skillBonus.ramAdd) * (1.0 + skillBonus.ramMul) * (1.0 + toolBonus.hwRamEff);

    // Network 기반 추가 배율 (툴 레벨 보너스 적용)
    int32_t networkLevel = user->GetNetworkLevel() + toolBonus.hwNetLevelAdd;
    if (networkLevel < 1) networkLevel = 1;
    double baseNetMul = 1.0 + (networkLevel * 0.05);
    double finalNetMul = (baseNetMul + skillBonus.netAdd) * (1.0 + skillBonus.netMul) * (1.0 + toolBonus.hwNetEff);

    // 기본 DPS = 하드웨어 기반
    double dps = finalDamage * finalMultiplier * finalNetMul;

    // 전체 데미지 % 보너스 (DMG_PER)
    dps *= (1.0 + toolBonus.dmgPer);

    // 섹터 테마별 데미지 보너스
    if (!theme.empty()) {
        double sectorBonus = 0.0;
        if (theme == "Bio") sectorBonus = toolBonus.dmgSectorBio;
        else if (theme == "Finance") sectorBonus = toolBonus.dmgSectorFinance;
        else if (theme == "Military") sectorBonus = toolBonus.dmgSectorMilitary;
        else if (theme == "Industry") sectorBonus = toolBonus.dmgSectorIndustry;
        dps *= (1.0 + sectorBonus);
    }

    // 보스 데미지 보너스 (layer 5만 보스전)
    if (layer == 5) {
        dps *= (1.0 + toolBonus.dmgBossPer);
    }

    return static_cast<int64_t>(dps);
}

int64_t MegaCorpSystem::GetEffectiveBossHp(std::shared_ptr<User> user, int64_t baseHp) {
    if (!user) return baseHp;

    User::ToolBonus toolBonus = user->CalculateToolBonus();
    if (toolBonus.bossHpMinus > 0.0) {
        // bossHpMinus는 음수 비율 (예: -0.10 = -10%)
        double reduction = std::abs(toolBonus.bossHpMinus);
        int64_t effectiveHp = static_cast<int64_t>(baseHp * (1.0 - reduction));
        return (effectiveHp > 0) ? effectiveHp : 1;  // 최소 1
    }
    return baseHp;
}

int32_t MegaCorpSystem::GetEffectiveTimeLimit(std::shared_ptr<User> user) {
    if (!user) return TIME_LIMIT_SECONDS;

    User::ToolBonus toolBonus = user->CalculateToolBonus();
    return TIME_LIMIT_SECONDS + static_cast<int32_t>(toolBonus.bossTimeAdd);
}

bool MegaCorpSystem::ValidateClearTime(std::shared_ptr<User> user, int64_t bossHp, int64_t damageDealt) {
    if (!user) return false;

    int64_t entryTime = user->GetMegaCorpEntryTime();
    if (entryTime <= 0) return false;

    int64_t now = std::time(nullptr);
    int64_t elapsedTime = now - entryTime;

    // 최소 시간 미만이면 무효
    if (elapsedTime < MIN_CLEAR_TIME_SECONDS) return false;

    // 시간 초과면 무효 (툴 효과 반영)
    if (elapsedTime > GetEffectiveTimeLimit(user)) return false;

    // DPS 검증 (테마 없이 일반 DPS로 검증)
    int64_t userDPS = CalculateUserDPS(user);
    int64_t maxPossibleDamage = userDPS * elapsedTime;

    // 클라이언트가 보고한 데미지가 가능한 범위 내인지 확인 (10% 여유)
    if (damageDealt > maxPossibleDamage * 1.1) return false;

    return true;
}

int32_t MegaCorpSystem::GetNextStageId(int32_t currentId) {
    // 다음 스테이지 존재 여부 확인
    int32_t nextId = currentId + 1;
    const MegaCorpData* nextStage = DataManager::Instance().GetMegaCorp(nextId);

    if (nextStage) {
        return nextId;
    }

    // 다음 스테이지가 없으면 현재 스테이지 유지 (마지막 스테이지)
    return currentId;
}
