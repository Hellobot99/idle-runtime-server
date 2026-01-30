#include "LevelSystem.h"

#include <iostream>

#include "../../Persistence/PersistenceManager.h"

// 경험치 획득 (자동 레벨업 체크 포함)
void LevelSystem::GainExp(std::shared_ptr<User> user, int64_t amount) {
    if (!user || amount <= 0) return;

    // 1. 경험치 추가
    user->AddExp(amount);

    std::cout << "[LevelSystem] User " << user->GetNickname() << " gained " << amount << " EXP (Total: "
              << user->GetExp() << ")" << std::endl;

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
        std::cout << "[LevelSystem] User " << user->GetNickname() << " has reached max level (" << currentLevel << ")"
                  << std::endl;
        return false;
    }

    // 필요한 누적 경험치와 비교
    if (currentExp >= nextLevelData->totalExp) {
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

    // 2. 보상 지급 (크레딧)
    if (expData->rewardCredit > 0) {
        uint64_t currentCredits = user->GetCredits();
        user->SetCredits(currentCredits + expData->rewardCredit);
        std::cout << "[LevelSystem] User " << user->GetNickname() << " received " << expData->rewardCredit
                  << " credits as level up reward" << std::endl;
    }

    // 3. DB 저장 (비동기)
    PersistenceManager::Instance().SaveUserCredits(user->GetPlayerId(), user->GetCredits());
    PersistenceManager::Instance().SaveUserLevelExp(user->GetPlayerId(), user->GetLevel(), user->GetExp());

    // 4. 클라이언트에 레벨업 알림 전송
    Protocol::S_Notice levelUpNotice;
    levelUpNotice.set_notice_text("🎉 레벨업! Lv." + std::to_string(newLevel) + " 달성! (보상: " +
                                   std::to_string(expData->rewardCredit) + " Credits)");
    levelUpNotice.set_notice_type(1);  // 1 = LevelUp Notice
    user->Send(Protocol::PacketId::S_NOTICE, levelUpNotice);

    // 5. 언락 기능이 있다면 추가 알림
    if (!expData->unlockFeature.empty()) {
        Protocol::S_Notice unlockNotice;
        unlockNotice.set_notice_text("🔓 새로운 기능 언락: " + expData->unlockFeature);
        unlockNotice.set_notice_type(2);  // 2 = Feature Unlock
        user->Send(Protocol::PacketId::S_NOTICE, unlockNotice);

        std::cout << "[LevelSystem] User " << user->GetNickname() << " unlocked: " << expData->unlockFeature
                  << std::endl;
    }

    std::cout << "[LevelSystem] User " << user->GetNickname() << " leveled up to " << newLevel << " (EXP: "
              << user->GetExp() << " / " << expData->totalExp << ")" << std::endl;

    // 6. 플레이어 정보 갱신 패킷 전송
    Protocol::S_PlayerInfo infoUpdate;
    infoUpdate.set_player_uid(user->GetPlayerId());
    infoUpdate.set_nickname(user->GetNickname());
    infoUpdate.set_credits(user->GetCredits());
    infoUpdate.set_level(user->GetLevel());
    infoUpdate.set_exp(user->GetExp());
    infoUpdate.set_cpu_level(user->GetCpuLevel());
    infoUpdate.set_ram_level(user->GetRamLevel());
    infoUpdate.set_network_level(user->GetNetworkLevel());
    // crew 정보는 필요시 추가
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
