#include "MegaCorpSystem.h"

#include <cmath>
#include <iostream>

#include "../../Logging/LogManager.h"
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

    // 2. 입장 가능 여부 확인 (클리어한 스테이지까지만 입장 가능)
    int32_t currentStageId = user->GetCurrentStageId();
    int32_t maxClearedId = user->GetMaxClearedId();

    // 현재 도전 중인 스테이지 또는 이미 클리어한 스테이지만 입장 가능
    if (stageId > currentStageId || (stageId < currentStageId && stageId > maxClearedId)) {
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

    // 4. 경과 시간 계산
    int64_t now = std::time(nullptr);
    int64_t elapsedTime = now - entryTime;
    if (elapsedTime < 1) elapsedTime = 1;  // std::time 초 단위 해상도 보정

    int32_t effectiveTimeLimit = GetEffectiveTimeLimit(user);
    if (elapsedTime > effectiveTimeLimit + 5) {  // 네트워크 지연 5초 여유
        user->SetMegaCorpEntryTime(0);
        result.message = "Time limit exceeded";
        return result;
    }

    // 5. DPS 검증: 유저 DPS * 경과시간 vs 클라이언트 보고 데미지
    int64_t userDPS = CalculateUserDPS(user, stageData->theme, stageData->layer);
    double serverCPS = user->CalculateCPS();
    // +1초: std::time 초 단위 해상도 보정 (실제 전투 시간이 최대 1초 더 길 수 있음)
    int64_t maxPossibleDamage = userDPS * (elapsedTime + 1);

    // [DEBUG] CPS/DPS 비교 출력
    {
        User::ToolBonus tb = user->CalculateToolBonus();
        int32_t cpuEff = user->GetCpuLevel() + tb.hwCpuLevelAdd;
        int32_t ramEff = user->GetRamLevel() + tb.hwRamLevelAdd;
        int32_t netEff = user->GetNetworkLevel() + tb.hwNetLevelAdd;
        std::cerr << "[MegaCorp][DEBUG] User=" << user->GetNickname()
                  << " stage=" << stageId << " theme=" << stageData->theme << " layer=" << stageData->layer
                  << "\n  [클라->서버] damageDealt=" << damageDealt
                  << "\n  [서버계산]  DPS=" << userDPS
                  << "  maxPossibleDmg=" << maxPossibleDamage << " (x1.2=" << static_cast<int64_t>(maxPossibleDamage * 1.2) << ")"
                  << "  elapsedTime=" << elapsedTime << "s"
                  << "\n  [서버계산]  CPS=" << static_cast<int64_t>(serverCPS)
                  << "\n  [HW]  cpu=" << user->GetCpuLevel() << "(eff=" << cpuEff << ")"
                  << "  ram=" << user->GetRamLevel() << "(eff=" << ramEff << ")"
                  << "  net=" << user->GetNetworkLevel() << "(eff=" << netEff << ")"
                  << "\n  [ToolBonus] hwCpuEff=" << tb.hwCpuEff
                  << "  hwRamEff=" << tb.hwRamEff
                  << "  hwNetEff=" << tb.hwNetEff
                  << "  synergyBoost=" << tb.synergyBoost
                  << "  statAllBoost=" << tb.statAllBoost
                  << "  dmgPer=" << tb.dmgPer
                  << std::endl;
    }

    if (damageDealt > maxPossibleDamage * 1.2) {  // 20% 여유 (프레임 누적 오차)
        user->SetMegaCorpEntryTime(0);
        result.message = "Damage exceeds possible amount. Suspicious activity.";
        std::cerr << "[MegaCorp] SUSPICIOUS: User " << user->GetNickname() << " dealt " << damageDealt
                  << " damage but max possible is " << maxPossibleDamage << std::endl;
        return result;
    }

    // 6. 실제 클리어 가능 여부 확인 (보스 HP에 툴 효과 반영)
    int64_t effectiveBossHp = GetEffectiveBossHp(user, stageData->maxHp);
    if (damageDealt < effectiveBossHp) {
        user->SetMegaCorpEntryTime(0);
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
            if (economySystem_) economySystem_->EarnMoney(user, rewardCredit);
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

    // [밸런스 로그] 메가코프 클리어 기록
    LogManager::Instance().LogMegaCorpClear(user->GetPlayerId(), user->GetLevel(), stageId, stageData->tier,
                                            static_cast<int32_t>(elapsedTime), static_cast<double>(userDPS),
                                            effectiveBossHp, rewardCredit, stageData->creditPerSec);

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
    double finalMultiplier =
        (baseMultiplier + skillBonus.ramAdd) * (1.0 + skillBonus.ramMul) * (1.0 + toolBonus.hwRamEff);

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
        if (theme == "Bio")
            sectorBonus = toolBonus.dmgSectorBio;
        else if (theme == "Finance")
            sectorBonus = toolBonus.dmgSectorFinance;
        else if (theme == "Military")
            sectorBonus = toolBonus.dmgSectorMilitary;
        else if (theme == "Industry")
            sectorBonus = toolBonus.dmgSectorIndustry;
        dps *= (1.0 + sectorBonus);
    }

    // 보스 데미지 보너스 (layer 5만 보스전)
    if (layer == 5) {
        dps *= (1.0 + skillBonus.bossDmg + toolBonus.dmgBossPer);
    }

    // 레벨/경험치 성장 배율
    double xpFactor = 1.0 + (user->GetLevel() * 0.1) + (std::log(1.0 + user->GetExp()) * 0.2);
    dps *= xpFactor;

    // 악명 레벨 배율
    double infamyMultiplier = 1.0 + (user->GetInfamyLevel() * 0.5);
    dps *= infamyMultiplier;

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
    if (elapsedTime < 1) elapsedTime = 1;

    // 시간 초과면 무효 (툴 효과 반영 + 네트워크 지연 여유)
    if (elapsedTime > GetEffectiveTimeLimit(user) + 5) return false;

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

MegaCorpSystem::FailResult MegaCorpSystem::FailStage(std::shared_ptr<User> user, int32_t stageId) {
    FailResult result;

    if (!user) {
        result.message = "Invalid user";
        return result;
    }

    // 1. 현재 도전 중인 스테이지인지 확인 (선택 사항이지만 안전장치로 추천)
    int32_t currentStageId = user->GetCurrentStageId();
    // (이슈 1 해결을 위해 stageId > currentStageId 체크로 유연하게 할 수도 있음)
    if (stageId > currentStageId) {
        result.message = "Invalid stage ID";
        return result;
    }

    // 2. 입장 상태 확인
    int64_t entryTime = user->GetMegaCorpEntryTime();
    if (entryTime <= 0) {
        // 이미 전투 중이 아님 (중복 요청일 수 있으므로 성공으로 처리해도 무방)
        result.success = true;
        result.message = "Not in battle";
        return result;
    }

    // 3. 전투 상태 해제 (가장 중요!)
    user->SetMegaCorpEntryTime(0);

    // 4. (선택) DB에 실패 로그 남기기?
    // PersistenceManager::Instance().SaveLog(...)

    result.success = true;
    result.message = "Stage failed/aborted successfully.";

    return result;
}
