#include "LevelSystem.h"

#include <iostream>

#include "../../Logging/LogManager.h"
#include "../../Persistence/PersistenceManager.h"
#include "../Object/Crew.h"
#include "../Object/CrewManager.h"
#include "EconomySystem.h"
#include "LeaderboardManager.h"

// 경험치 획득 (자동 레벨업 체크 포함)
void LevelSystem::GainExp(std::shared_ptr<User> user, int64_t amount) {
    if (!user || amount <= 0) return;

    // 1. 경험치 추가
    user->AddExp(amount);

    // 2. 레벨업 체크 (연속 레벨업 가능)
    while (TryLevelUp(user)) {
        // TryLevelUp 내부에서 레벨업 처리
    }
}

// 레벨업 가능 여부 체크 및 처리
bool LevelSystem::TryLevelUp(std::shared_ptr<User> user) {
    if (!user) return false;

    int32_t currentLevel = user->GetLevel();
    int64_t currentExp = user->GetExp();

    // 다음 레벨 정보 가져오기
    int32_t nextLevel = currentLevel + 1;
    const ExpData* nextLevelData = DataManager::Instance().GetExpData(nextLevel);

    if (!nextLevelData) {
        // 최대 레벨 도달
        return false;
    }

    // 필요한 누적 경험치와 비교
    if (currentExp >= nextLevelData->requiredExp) {
        // 레벨업!
        ProcessLevelUp(user, nextLevel, nextLevelData);
        return true;  // 연속 레벨업을 위해 true 반환
    }

    return false;
}

// 레벨업 처리 (보상 지급 + 클라이언트 알림)
void LevelSystem::ProcessLevelUp(std::shared_ptr<User> user, int32_t newLevel, const ExpData* expData) {
    if (!user || !expData) return;

    // 1. 레벨 갱신
    user->SetLevel(newLevel);

    // 리더보드 업데이트
    if (leaderboardManager_) {
        leaderboardManager_->UpdateLevel(user->GetPlayerId(), user->GetNickname(), user->GetLevel(), user->GetExp());
    }

    // 2. DB 저장 (비동기)
    PersistenceManager::Instance().SaveUserLevelExp(user->GetPlayerId(), user->GetLevel(), user->GetExp());

    // 4. 클라이언트에 레벨업 알림 전송
    Protocol::S_Notice levelUpNotice;
    levelUpNotice.set_notice_text("레벨업! Lv." + std::to_string(newLevel) +
                                  " 달성! (보상: " + std::to_string(expData->rewardCredit) + " Credits)");
    levelUpNotice.set_notice_type(1);  // 1 = LevelUp Notice
    user->Send(Protocol::PacketId::S_NOTICE, levelUpNotice);

    // 5. 언락 기능이 있다면 추가 알림
    if (!expData->unlockFeature.empty()) {
        Protocol::S_Notice unlockNotice;
        unlockNotice.set_notice_text("새로운 기능 언락: " + expData->unlockFeature);
        unlockNotice.set_notice_type(2);  // 2 = Feature Unlock
        user->Send(Protocol::PacketId::S_NOTICE, unlockNotice);
    }

    // [밸런스 로그] 레벨업 기록
    int32_t oldLevel = newLevel - 1;
    LogManager::Instance().LogLevelUp(user->GetPlayerId(), oldLevel, newLevel, user->GetExp(), expData->rewardCredit,
                                      0,  // time_spent_seconds는 추후 구현 가능
                                      user->CalculateCPS());

    // 6. 플레이어 정보 갱신 패킷 전송
    Protocol::S_PlayerInfo infoUpdate;
    infoUpdate.set_player_uid(user->GetPlayerId());
    infoUpdate.set_nickname(user->GetNickname());
    infoUpdate.set_credits(user->GetCredits());
    infoUpdate.set_dia(user->GetDia());
    infoUpdate.set_level(user->GetLevel());
    infoUpdate.set_exp(user->GetExp());
    infoUpdate.set_cpu_level(user->GetCpuLevel());
    infoUpdate.set_ram_level(user->GetRamLevel());
    infoUpdate.set_network_level(user->GetNetworkLevel());
    infoUpdate.set_crew_id(user->GetCrewId());
    if (user->GetCrewId() > 0 && crewManager_) {
        auto crew = crewManager_->GetCrew(user->GetCrewId());
        if (crew) {
            infoUpdate.set_crew_name(crew->GetName());
            infoUpdate.set_crew_role(crew->GetMemberRole(user->GetPlayerId()));
        }
    }
    for (int toolId : user->GetOwnedTools()) {
        infoUpdate.add_owned_tools(toolId);
    }
    for (int toolId : user->GetEquippedTools()) {
        infoUpdate.add_equipped_tools(toolId);
    }
    infoUpdate.set_threat_level(user->CalculateThreatLevel());
    infoUpdate.set_infamy_level(user->GetInfamyLevel());
    infoUpdate.set_infamy_points(user->GetInfamyPoints());
    for (int skillId : user->GetSkills()) {
        infoUpdate.add_skills(skillId);
    }
    infoUpdate.set_icon_id(user->GetIconId());
    for (const auto& [id, dlg] : DataManager::Instance().GetAllDialogs()) {
        auto* flag = infoUpdate.add_dialog_unlock_flag();
        flag->set_dialog_id(id);
        flag->set_unlocked(user->IsDialogUnlocked(id));
    }
    user->Send(Protocol::PacketId::S_PLAYER_INFO, infoUpdate);
}

// 특정 레벨까지 필요한 총 경험치 반환
int64_t LevelSystem::GetRequiredExpForLevel(int32_t targetLevel) {
    const ExpData* expData = DataManager::Instance().GetExpData(targetLevel);
    if (expData) {
        return expData->totalExp;
    }
    return 0;
}
