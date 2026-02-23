#include "AchievementSystem.h"

#include <algorithm>
#include <iostream>

#include "../../Gen/Protocol.pb.h"
#include "../../Persistence/PersistenceManager.h"
#include "../DataManager.h"
#include "../Object/User.h"
#include "EconomySystem.h"

void AchievementSystem::OnEvent(std::shared_ptr<User> user, const std::string& eventTrigger) {
    if (!user) return;

    auto& dm = DataManager::Instance();
    const auto& ids = dm.GetAchievementsByTrigger(eventTrigger);

    for (int achId : ids) {
        // 이미 완료된 업적은 스킵
        if (user->IsAchievementCompleted(achId)) continue;

        const auto* ach = dm.GetAchievement(achId);
        if (!ach) continue;

        int64_t currentVal = EvaluateCheckKey(user, ach->checkKey);
        if (currentVal < static_cast<int64_t>(ach->targetValue)) continue;

        // === 달성! ===
        user->AddCompletedAchievement(achId);

        // 보상 지급
        if (ach->rewardType == "CREDIT") {
            if (economySystem_) {
                economySystem_->EarnMoney(user, ach->rewardValue);
            }
        } else if (ach->rewardType == "GEM") {
            int64_t newDia = user->GetDia() + ach->rewardValue;
            user->SetDia(newDia);
            PersistenceManager::Instance().SaveUserDia(user->GetPlayerId(), newDia);
        } else if (ach->rewardType == "TITLE") {
            std::string titleKey = "TITLE_" + std::to_string(ach->rewardValue);
            user->SetCounter(titleKey, 1);
            PersistenceManager::Instance().SaveCounter(user->GetPlayerId(), titleKey, 1);
        }

        // DB에 업적 완료 저장
        PersistenceManager::Instance().SaveAchievement(user->GetPlayerId(), achId);

        // 클라이언트에 알림 전송
        Protocol::S_AchievementComplete noti;
        noti.set_achievement_id(achId);
        noti.set_name(ach->name);
        noti.set_description(ach->description);
        noti.set_reward_type(ach->rewardType);
        noti.set_reward_value(ach->rewardValue);
        user->Send(Protocol::PacketId::S_ACHIEVEMENT_COMPLETE, noti);

        // GEM 보상: S_ACHIEVEMENT_COMPLETE 이후에 동기화 (클라이언트가 알림에서 dia를 직접 더하므로
        // S_UPDATE_GOODS를 나중에 보내야 올바른 값으로 덮어써짐)
        if (ach->rewardType == "GEM") {
            Protocol::S_UpdateGoods syncPkt;
            syncPkt.set_current_credits(user->GetCredits());
            syncPkt.set_current_dia(user->GetDia());
            syncPkt.set_current_exp(user->GetExp());
            syncPkt.set_current_level(user->GetLevel());
            user->Send(Protocol::PacketId::S_UPDATE_GOODS, syncPkt);
        }

        // 업적 달성 시 ON_ACHIEVEMENT_COMPLETE 트리거 (재귀 호출)
        if (eventTrigger != "ON_ACHIEVEMENT_COMPLETE") {
            OnEvent(user, "ON_ACHIEVEMENT_COMPLETE");
        }
    }
}

int64_t AchievementSystem::EvaluateCheckKey(std::shared_ptr<User> user, const std::string& key) {
    if (!user) return 0;

    // 직접 User 필드에서 읽을 수 있는 키들
    if (key == "CPU_LEVEL") return user->GetCpuLevel();
    if (key == "RAM_LEVEL") return user->GetRamLevel();
    if (key == "NET_LEVEL") return user->GetNetworkLevel();
    if (key == "ANY_HW_LEVEL") {
        return std::max({(int64_t)user->GetCpuLevel(),
                         (int64_t)user->GetRamLevel(),
                         (int64_t)user->GetNetworkLevel()});
    }
    if (key == "TOTAL_HW_LEVEL") {
        return (int64_t)user->GetCpuLevel() + user->GetRamLevel() + user->GetNetworkLevel();
    }
    if (key == "ALL_HW_LEVEL_MIN") {
        return std::min({(int64_t)user->GetCpuLevel(),
                         (int64_t)user->GetRamLevel(),
                         (int64_t)user->GetNetworkLevel()});
    }
    if (key == "MAX_STAGE") {
        // megacorp ID는 7001부터이므로 tier = id - 7000
        int32_t maxCleared = user->GetMaxClearedId();
        return (maxCleared > 7000) ? (maxCleared - 7000) : 0;
    }
    if (key == "CURRENT_CREDIT") return static_cast<int64_t>(user->GetCredits());
    if (key == "TOOL_COUNT") return static_cast<int64_t>(user->GetOwnedTools().size());
    if (key == "IS_IN_CREW") return (user->GetCrewId() > 0) ? 1 : 0;
    if (key == "INFAMY_LEVEL") return user->GetInfamyLevel();
    if (key == "TOTAL_ACHIEVEMENTS") return static_cast<int64_t>(user->GetCompletedAchievements().size());

    // 그 외는 범용 카운터에서 조회
    return user->GetCounter(key);
}
