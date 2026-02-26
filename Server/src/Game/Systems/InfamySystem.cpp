#include "InfamySystem.h"

#include <iostream>

#include "LeaderboardManager.h"

InfamySystem::FormatResult InfamySystem::Format(std::shared_ptr<User> user) {
    FormatResult result;

    if (!user) {
        result.message = "Invalid user";
        return result;
    }

    // 1. 조건 확인: 레벨 >= 100
    if (user->GetLevel() < FORMAT_REQUIRED_LEVEL) {
        result.message = "Level " + std::to_string(FORMAT_REQUIRED_LEVEL) + " required. Current: " +
                          std::to_string(user->GetLevel());
        return result;
    }

    // 2. 조건 확인: maxClearedId >= 7050
    if (user->GetMaxClearedId() < FORMAT_REQUIRED_CLEAR_ID) {
        result.message = "Stage " + std::to_string(FORMAT_REQUIRED_CLEAR_ID) + " clear required. Current: " +
                          std::to_string(user->GetMaxClearedId());
        return result;
    }

    // 3. 획득 포인트 계산: 1 + (maxClearedId - 7001) / 25
    int64_t earnedPoints = FORMAT_BASE_POINTS +
                            (user->GetMaxClearedId() - FORMAT_REQUIRED_CLEAR_ID) / 25;

    // 4. 새 악명 레벨/포인트
    int32_t newInfamyLevel = user->GetInfamyLevel() + 1;
    int64_t newTotalPoints = user->GetInfamyPoints() + earnedPoints;

    // 5. START_LV_ADD 스킬 효과로 시작 레벨 계산 (기존 스킬 보존)
    int32_t startLevel = CalculateStartLevel(user);

    // 6. 유저 상태 리셋
    user->SetCredits(0);
    user->SetCpuLevel(1);
    user->SetRamLevel(1);
    user->SetNetworkLevel(1);
    user->SetLevel(startLevel);
    user->SetExp(0);
    user->SetPendingExp(0.0);

    // 메가코프 초기화
    user->SetCurrentStageId(7001);
    user->SetMaxClearedId(0);
    user->SetMegaCorpEntryTime(0);
    user->SetTotalCreditPerSec(0.0);

    // 악명 갱신
    user->SetInfamyLevel(newInfamyLevel);
    user->SetInfamyPoints(newTotalPoints);

    // 리더보드 업데이트 (포맷 시 모든 리더보드 갱신)
    if (leaderboardManager_) {
        leaderboardManager_->UpdateInfamy(user->GetPlayerId(), user->GetNickname(),
                                          newInfamyLevel, newTotalPoints);
        leaderboardManager_->UpdateLevel(user->GetPlayerId(), user->GetNickname(),
                                         user->GetLevel(), user->GetExp());
        leaderboardManager_->UpdateCredits(user->GetPlayerId(), user->GetNickname(),
                                           user->GetCredits());
    }

    // 7. DB 저장
    PersistenceManager::Instance().SaveInfamyFormat(
        user->GetPlayerId(), newInfamyLevel, newTotalPoints, startLevel);

    // 8. 결과
    result.success = true;
    result.newInfamyLevel = newInfamyLevel;
    result.earnedPoints = earnedPoints;
    result.totalPoints = newTotalPoints;
    result.message = "FORMAT C: /S /Q complete. Infamy level " + std::to_string(newInfamyLevel);

    return result;
}

InfamySystem::BuySkillResult InfamySystem::BuySkill(std::shared_ptr<User> user, int32_t skillId) {
    BuySkillResult result;
    result.skillId = skillId;

    if (!user) {
        result.message = "Invalid user";
        return result;
    }

    // 1. 스킬 데이터 존재 확인
    const SkillTreeData* skillData = DataManager::Instance().GetSkillTree(skillId);
    if (!skillData) {
        result.remainPoints = user->GetInfamyPoints();
        result.message = "Skill not found";
        return result;
    }

    // 2. 이미 보유 중인지 확인
    if (user->HasSkill(skillId)) {
        result.remainPoints = user->GetInfamyPoints();
        result.message = "Already owned";
        return result;
    }

    // 3. 포인트 확인
    if (user->GetInfamyPoints() < skillData->cost) {
        result.remainPoints = user->GetInfamyPoints();
        result.message = "Not enough infamy points";
        return result;
    }

    // 4. 구매 처리
    user->SetInfamyPoints(user->GetInfamyPoints() - skillData->cost);
    user->AddSkill(skillId);

    // 리더보드 업데이트
    if (leaderboardManager_) {
        leaderboardManager_->UpdateInfamy(user->GetPlayerId(), user->GetNickname(),
                                          user->GetInfamyLevel(), user->GetInfamyPoints());
    }

    // 5. DB 저장
    PersistenceManager::Instance().AddUserSkill(user->GetPlayerId(), skillId);
    PersistenceManager::Instance().SaveInfamyPoints(user->GetPlayerId(), user->GetInfamyPoints());

    // 6. 결과
    result.success = true;
    result.remainPoints = user->GetInfamyPoints();
    result.message = "Skill acquired: " + skillData->name;

    return result;
}

int32_t InfamySystem::CalculateStartLevel(std::shared_ptr<User> user) {
    int32_t startLevel = 1;

    for (int skillId : user->GetSkills()) {
        const SkillTreeData* skill = DataManager::Instance().GetSkillTree(skillId);
        if (skill && skill->effect == "START_LV_ADD") {
            startLevel += static_cast<int32_t>(skill->value);
        }
    }

    return startLevel;
}
