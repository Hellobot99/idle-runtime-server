#include "User.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>

#include "../../Logging/LogManager.h"
#include "../DataManager.h"
#include "Config/ConfigManager.h"

// 현재 시각을 밀리초로 반환
static int64_t GetCurrentTimeMs() {
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

User::SkillBonus User::CalculateSkillBonus() const {
    SkillBonus bonus;

    for (int skillId : skills_) {
        const SkillTreeData* skill = DataManager::Instance().GetSkillTree(skillId);
        if (!skill) continue;

        // 효과 타입에 따라 보너스 누적
        if (skill->effect == "CPU_ADD") {
            bonus.cpuAdd += skill->value;
        } else if (skill->effect == "CPU_MUL") {
            bonus.cpuMul += skill->value;
        } else if (skill->effect == "RAM_ADD") {
            bonus.ramAdd += skill->value;
        } else if (skill->effect == "RAM_MUL") {
            bonus.ramMul += skill->value;
        } else if (skill->effect == "NET_ADD") {
            bonus.netAdd += skill->value;
        } else if (skill->effect == "NET_MUL") {
            bonus.netMul += skill->value;
        } else if (skill->effect == "CREDIT_MUL") {
            bonus.creditMul += skill->value;
        } else if (skill->effect == "BOSS_DMG") {
            bonus.bossDmg += skill->value;
        } else if (skill->effect == "SHOP_DISCOUNT") {
            bonus.shopDiscount += skill->value;
        }
        // START_LV_ADD는 게임 시작 시 한 번만 적용되므로 여기서는 무시
    }

    return bonus;
}

// ===== 툴 시스템 =====

bool User::EquipTool(int toolId) {
    // 보유 확인
    if (!HasTool(toolId)) return false;

    // 이미 장착 중인지 확인
    for (int id : equippedTools_) {
        if (id == toolId) return false;
    }

    // 슬롯 여유 확인
    if (static_cast<int>(equippedTools_.size()) >= GetMaxToolSlots()) return false;

    equippedTools_.push_back(toolId);
    return true;
}

bool User::UnequipTool(int toolId) {
    auto it = std::find(equippedTools_.begin(), equippedTools_.end(), toolId);
    if (it == equippedTools_.end()) return false;

    equippedTools_.erase(it);
    return true;
}

void User::UnequipAllTool() {
    equippedTools_.clear();
}

int User::GetMaxToolSlots() const {
    int slots = BASE_TOOL_SLOTS;

    // 레벨에 따른 슬롯 증가 (exp.csv 기준)
    if (level_ >= 100)
        slots = 7;
    else if (level_ >= 50)
        slots = 6;
    else if (level_ >= 25)
        slots = 5;
    else if (level_ >= 10)
        slots = 4;

    // 장착 툴의 MAX_TOOL_SLOT_ADD 보너스
    for (int toolId : equippedTools_) {
        const ToolData* tool = DataManager::Instance().GetTool(toolId);
        if (tool && tool->effectType == ToolEffectType::MAX_TOOL_SLOT_ADD) {
            slots += static_cast<int>(tool->effectValue);
        }
    }

    return slots;
}

User::ToolBonus User::CalculateToolBonus() const {
    ToolBonus bonus;

    // 1차: 시너지 부스트 합산 (SYNERGY_TOOL_BOOST, STAT_ALL_BOOST)
    double synergyMul = 0.0;
    double statAllMul = 0.0;

    for (int toolId : equippedTools_) {
        const ToolData* tool = DataManager::Instance().GetTool(toolId);
        if (!tool) continue;

        if (tool->effectType == ToolEffectType::SYNERGY_TOOL_BOOST) {
            synergyMul += tool->effectValue;
        } else if (tool->effectType == ToolEffectType::STAT_ALL_BOOST) {
            statAllMul += tool->effectValue;
        }
    }

    double boostMultiplier = 1.0 + synergyMul + statAllMul;

    // 2차: 각 툴 효과 합산 (시너지 배율 적용)
    for (int toolId : equippedTools_) {
        const ToolData* tool = DataManager::Instance().GetTool(toolId);
        if (!tool) continue;

        double val = tool->effectValue;

        // 시너지/스탯올은 자기 자신에게 적용하지 않음
        if (tool->effectType == ToolEffectType::SYNERGY_TOOL_BOOST) {
            bonus.synergyBoost += val;
            continue;
        }
        if (tool->effectType == ToolEffectType::STAT_ALL_BOOST) {
            bonus.statAllBoost += val;
            continue;
        }

        // 시너지 배율 적용
        double boostedVal = val * boostMultiplier;

        switch (tool->effectType) {
            // 클릭
            case ToolEffectType::CLICK_DMG_PER:
            case ToolEffectType::DMG_CLICK_PER:
                bonus.clickDmgPer += boostedVal;
                break;
            case ToolEffectType::AUTO_CLICK_CPS:
                bonus.autoClickCps += val;  // CPS는 시너지 미적용 (정수값)
                break;

            // 하드웨어 효율
            case ToolEffectType::HW_CPU_EFFICIENCY:
                bonus.hwCpuEff += boostedVal;
                break;
            case ToolEffectType::HW_RAM_EFFICIENCY:
                bonus.hwRamEff += boostedVal;
                break;
            case ToolEffectType::HW_NET_EFFICIENCY:
                bonus.hwNetEff += boostedVal;
                break;
            case ToolEffectType::HW_ALL_EFFICIENCY:
                bonus.hwCpuEff += boostedVal;
                bonus.hwRamEff += boostedVal;
                bonus.hwNetEff += boostedVal;
                break;
            case ToolEffectType::HW_CPU_RAM_DUAL:
                bonus.hwCpuEff += boostedVal;
                bonus.hwRamEff += boostedVal;
                break;
            case ToolEffectType::HW_CPU_NET_DUAL:
                bonus.hwCpuEff += boostedVal;
                bonus.hwNetEff += boostedVal;
                break;

            // 하드웨어 레벨
            case ToolEffectType::HW_CPU_LEVEL_ADD:
                bonus.hwCpuLevelAdd += static_cast<int>(boostedVal);  // 수정 후 (시너지 적용)
                break;
            case ToolEffectType::HW_RAM_LEVEL_ADD:
                bonus.hwRamLevelAdd += static_cast<int>(boostedVal);  // 수정 후 (시너지 적용)
                break;
            case ToolEffectType::HW_NET_LEVEL_ADD:
                bonus.hwNetLevelAdd += static_cast<int>(boostedVal);  // 수정 후 (시너지 적용)
                break;

            // 데미지
            case ToolEffectType::DMG_PER:
                bonus.dmgPer += boostedVal;
                break;
            case ToolEffectType::DMG_BOSS_PER:
                bonus.dmgBossPer += boostedVal;
                break;
            case ToolEffectType::DMG_SECTOR_BIO:
                bonus.dmgSectorBio += boostedVal;
                break;
            case ToolEffectType::DMG_SECTOR_FINANCE:
                bonus.dmgSectorFinance += boostedVal;
                break;
            case ToolEffectType::DMG_SECTOR_MILITARY:
                bonus.dmgSectorMilitary += boostedVal;
                break;
            case ToolEffectType::DMG_SECTOR_INDUSTRY:
                bonus.dmgSectorIndustry += boostedVal;
                break;
            case ToolEffectType::DMG_SECTOR_ALL:
                bonus.dmgSectorBio += boostedVal;
                bonus.dmgSectorFinance += boostedVal;
                bonus.dmgSectorMilitary += boostedVal;
                bonus.dmgSectorIndustry += boostedVal;
                break;

            // 수입
            case ToolEffectType::INCOME_CREDIT_PER:
                bonus.incomeCreditPer += boostedVal;
                break;
            case ToolEffectType::INCOME_EXP_PER:
                bonus.incomeExpPer += boostedVal;
                break;
            case ToolEffectType::INCOME_ALL_PER:
                bonus.incomeCreditPer += boostedVal;
                bonus.incomeExpPer += boostedVal;
                break;

            // 보상
            case ToolEffectType::REWARD_OFFLINE_EFFICIENCY:
                bonus.rewardOffline += boostedVal;
                break;
            case ToolEffectType::REWARD_BOSS_CREDIT_PER:
                bonus.rewardBossCredit += boostedVal;
                break;

            // 보스전
            case ToolEffectType::BATTLE_BOSS_TIME_ADD:
                bonus.bossTimeAdd += val;  // 시간은 시너지 미적용
                break;
            case ToolEffectType::BOSS_MAX_HP_MINUS:
                bonus.bossHpMinus += val;  // HP감소는 시너지 미적용
                break;

            // 유틸리티
            case ToolEffectType::MAX_TOOL_SLOT_ADD:
                bonus.toolSlotAdd += static_cast<int>(val);
                break;

            default:
                break;
        }
    }

    return bonus;
}

double User::GetSectorDamageMultiplier(const std::string& theme) const {
    ToolBonus bonus = CalculateToolBonus();

    // 전체 데미지 배율 + 섹터별 배율
    double sectorBonus = 0.0;
    if (theme == "Bio")
        sectorBonus = bonus.dmgSectorBio;
    else if (theme == "Finance")
        sectorBonus = bonus.dmgSectorFinance;
    else if (theme == "Military")
        sectorBonus = bonus.dmgSectorMilitary;
    else if (theme == "Industry")
        sectorBonus = bonus.dmgSectorIndustry;

    // (1 + 전체데미지%) * (1 + 섹터데미지%)
    return (1.0 + bonus.dmgPer) * (1.0 + sectorBonus);
}

// ===== 위협도 계산 =====

int64_t User::CalculateThreatLevel() const {
    ToolBonus toolBonus = CalculateToolBonus();
    SkillBonus skillBonus = CalculateSkillBonus();

    // 1. Hardware Score (MegaCorpSystem DPS 공식과 동일, 섹터/보스 보너스 제외)
    int32_t effectiveCpu = cpuLevel_ + toolBonus.hwCpuLevelAdd;
    int32_t effectiveRam = ramLevel_ + toolBonus.hwRamLevelAdd;
    int32_t effectiveNet = networkLevel_ + toolBonus.hwNetLevelAdd;

    double cpuScore =
        (100.0 * effectiveCpu * 1.2 + skillBonus.cpuAdd) * (1.0 + skillBonus.cpuMul) * (1.0 + toolBonus.hwCpuEff);

    double ramFactor =
        (1.0 + effectiveRam * 0.1 + skillBonus.ramAdd) * (1.0 + skillBonus.ramMul) * (1.0 + toolBonus.hwRamEff);

    double netFactor =
        (1.0 + effectiveNet * 0.05 + skillBonus.netAdd) * (1.0 + skillBonus.netMul) * (1.0 + toolBonus.hwNetEff);

    double hwScore = cpuScore * ramFactor * netFactor;

    // 전체 데미지 보너스 적용
    hwScore *= (1.0 + toolBonus.dmgPer);

    // 2. XP Factor (레벨 + 누적 경험치)
    double xpFactor = 1.0 + (level_ * 0.1) + (std::log1p(static_cast<double>(exp_)) * 0.2);

    // 3. Infamy Multiplier (악명 레벨당 +50%)
    double infamyMultiplier = 1.0 + (infamyLevel_ * 0.5);

    // 4. Final
    return std::max<int64_t>(0, static_cast<int64_t>(hwScore * xpFactor * infamyMultiplier));
}

// ===== 크루 버프 =====

void User::SetCrewBuffs(double cpsBonus, double creditBonus) {
    crewCpsBonus_ = cpsBonus;
    crewCreditBonus_ = creditBonus;
}

void User::ClearCrewBuffs() {
    crewCpsBonus_ = 0.0;
    crewCreditBonus_ = 0.0;
}

// ===== CPS 온디맨드 계산 =====

// CPS 계산 (EconomySystem::CalculateIncomePerTick 로직과 동일)
double User::CalculateCPS() const {
    // === 스킬 보너스 계산 ===
    SkillBonus skillBonus = CalculateSkillBonus();

    // === 툴 보너스 계산 ===
    ToolBonus toolBonus = CalculateToolBonus();

    // === 하드웨어 시너지 계산 (스킬 + 툴 보너스 적용) ===
    // [밸런스 패치 v2.0] 툴 효율을 덧셈으로 변경, 효율 캡 추가

    // 1. CPU: 기본 수입 결정
    int32_t cpuLevel = cpuLevel_ + toolBonus.hwCpuLevelAdd;
    if (cpuLevel < 1) cpuLevel = 1;
    double baseCpuIncome = 10.0 * cpuLevel * 1.1;

    // 스킬 보너스 적용 (곱셈)
    double cpuAfterSkill = (baseCpuIncome + skillBonus.cpuAdd) * (1.0 + skillBonus.cpuMul);

    // 툴 효율은 덧셈 (기본값의 % 만큼 추가, config에서 캡 읽기)
    double toolCpuEff = toolBonus.hwCpuEff;
    double cpuCap = ConfigManager::Instance().GetCPUEfficiencyCap();
    if (toolCpuEff > cpuCap) {
        // [밸런스 로그] CPU 효율 캡 도달
        LogManager::Instance().LogBalanceWarning(playerId_, level_, "CPU_EFF_CAP", toolCpuEff, cpuCap,
                                                 "CPU tool efficiency capped");
        toolCpuEff = cpuCap;
    }
    double finalCpuIncome = cpuAfterSkill + (baseCpuIncome * toolCpuEff);

    // 2. RAM: 해킹 라인 수
    int32_t ramLevel = ramLevel_ + toolBonus.hwRamLevelAdd;
    if (ramLevel < 1) ramLevel = 1;
    double baseRamLines = 1.0 + (ramLevel / 2.0);

    // 스킬 보너스 적용
    double ramAfterSkill = (baseRamLines + skillBonus.ramAdd) * (1.0 + skillBonus.ramMul);

    // 툴 효율 덧셈 (config에서 캡 읽기)
    double toolRamEff = toolBonus.hwRamEff;
    double ramCap = ConfigManager::Instance().GetRAMEfficiencyCap();
    if (toolRamEff > ramCap) {
        // [밸런스 로그] RAM 효율 캡 도달
        LogManager::Instance().LogBalanceWarning(playerId_, level_, "RAM_EFF_CAP", toolRamEff, ramCap,
                                                 "RAM tool efficiency capped");
        toolRamEff = ramCap;
    }
    double finalRamLines = ramAfterSkill + (baseRamLines * toolRamEff);

    // 3. Network: 속도 가속 배율
    int32_t networkLevel = networkLevel_ + toolBonus.hwNetLevelAdd;
    if (networkLevel < 1) networkLevel = 1;
    double baseNetworkMul = 1.0 + (networkLevel * 0.15);

    // 스킬 보너스 적용
    double netAfterSkill = (baseNetworkMul + skillBonus.netAdd) * (1.0 + skillBonus.netMul);

    // 툴 효율 덧셈 (config에서 캡 읽기)
    double toolNetEff = toolBonus.hwNetEff;
    double netCap = ConfigManager::Instance().GetNetworkEfficiencyCap();
    if (toolNetEff > netCap) {
        // [밸런스 로그] NET 효율 캡 도달
        LogManager::Instance().LogBalanceWarning(playerId_, level_, "NET_EFF_CAP", toolNetEff, netCap,
                                                 "Network tool efficiency capped");
        toolNetEff = netCap;
    }
    double finalNetworkMul = netAfterSkill + (baseNetworkMul * toolNetEff);

    // === 최종 수입 계산 ===
    double finalIncome = finalCpuIncome * finalRamLines * finalNetworkMul;

    // 크레딧 획득량 % 보너스 (최대 300% 캡)
    double creditBonus = toolBonus.incomeCreditPer;
    if (creditBonus > 3.0) {
        // [밸런스 로그] 크레딧 보너스 캡 도달
        LogManager::Instance().LogBalanceWarning(playerId_, level_, "CREDIT_BONUS_CAP", creditBonus, 3.0,
                                                 "Credit bonus capped at 300%");
        creditBonus = 3.0;
    }
    finalIncome *= (1.0 + creditBonus + skillBonus.creditMul);

    // === 로그 스케일링 소프트 캡 (극단적 배율 방지) ===
    // config에서 캡 값 읽기
    double baseIncome = baseCpuIncome * baseRamLines * baseNetworkMul;
    double totalMultiplier = finalIncome / baseIncome;
    double multiplierCap = ConfigManager::Instance().GetTotalMultiplierCap();

    if (totalMultiplier > multiplierCap) {
        // [밸런스 로그] 로그 스케일링 적용
        double originalMultiplier = totalMultiplier;
        // 캡 이후부터는 로그 증가
        totalMultiplier = multiplierCap + std::log10(totalMultiplier - (multiplierCap - 1.0));
        finalIncome = baseIncome * totalMultiplier;

        LogManager::Instance().LogBalanceWarning(playerId_, level_, "LOG_SCALING", originalMultiplier, totalMultiplier,
                                                 "Total multiplier exceeded cap, log scaling applied");
    }

    // 크루 버프 적용
    if (crewCpsBonus_ > 0.0 || crewCreditBonus_ > 0.0) {
        finalIncome *= (1.0 + crewCpsBonus_ + crewCreditBonus_);
    }

    // 메가코프 점령 수입 (flat 추가, 배율 무관)
    finalIncome += megaCorpTotalCreditPerSec_;

    // 주의: 월드 이벤트 배율은 서버에서만 적용 가능 (클라는 모름)
    // 클라이언트는 이 값으로 근사치만 계산

    return finalIncome;
}