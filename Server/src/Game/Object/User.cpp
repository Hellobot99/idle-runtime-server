#include "User.h"

#include "../DataManager.h"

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
        }
        // START_LV_ADD는 게임 시작 시 한 번만 적용되므로 여기서는 무시
    }

    return bonus;
}
