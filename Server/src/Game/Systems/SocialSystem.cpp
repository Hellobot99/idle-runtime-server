#include "SocialSystem.h"

#include <iostream>

#include "../../Gen/Protocol.pb.h"
#include "../../Network/Server.h"
#include "../Object/User.h"

extern Server* g_Server;

void SocialSystem::BroadcastGlobal(BroadcastType type, const std::string& message) {
    if (!g_Server) return;

    Protocol::S_Notice notice;
    notice.set_notice_type(static_cast<int32_t>(type));
    notice.set_notice_text(message);

    g_Server->Broadcast(Protocol::PacketId::S_NOTICE, notice);

    std::cout << "[SocialSystem] Global Broadcast: " << message << std::endl;
}

void SocialSystem::BroadcastFirstClear(std::shared_ptr<User> user, const std::string& stageName) {
    if (!user) return;

    std::string message = "[GLOBAL] " + user->GetNickname() + " has breached " + stageName + "!";
    BroadcastGlobal(BroadcastType::FIRST_CLEAR, message);
}

void SocialSystem::BroadcastRareItem(std::shared_ptr<User> user, const std::string& itemName) {
    if (!user) return;

    std::string message = "[GLOBAL] " + user->GetNickname() + " obtained [" + itemName + "]!";
    BroadcastGlobal(BroadcastType::RARE_ITEM, message);
}

void SocialSystem::BroadcastMilestone(std::shared_ptr<User> user, const std::string& milestoneName) {
    if (!user) return;

    std::string message = "[GLOBAL] " + user->GetNickname() + " " + milestoneName + "!";
    BroadcastGlobal(BroadcastType::MILESTONE, message);
}

void SocialSystem::BroadcastCrewAchievement(const std::string& crewName, const std::string& achievement) {
    std::string message = "[GLOBAL] Crew '" + crewName + "' " + achievement + "!";
    BroadcastGlobal(BroadcastType::CREW_ACHIEVEMENT, message);
}

void SocialSystem::BroadcastSystemAlert(const std::string& message) {
    BroadcastGlobal(BroadcastType::SYSTEM_ALERT, "[ALERT] " + message);
}
