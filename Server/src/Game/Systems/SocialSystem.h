#pragma once

#include <memory>
#include <string>

class User;

// 글로벌 브로드캐스트 타입
enum class BroadcastType {
    NONE = 0,
    FIRST_CLEAR = 1,      // 최초 스테이지 클리어
    RARE_ITEM = 2,        // 희귀 아이템 획득
    MILESTONE = 3,        // 마일스톤 달성 (레벨 등)
    CREW_ACHIEVEMENT = 4, // 크루 업적 달성
    SYSTEM_ALERT = 5,     // 시스템 공지
};

class SocialSystem {
   public:
    SocialSystem() = default;
    ~SocialSystem() = default;

    // ===== 글로벌 브로드캐스트 =====

    // 전체 유저에게 브로드캐스트 전송
    void BroadcastGlobal(BroadcastType type, const std::string& message);

    // 최초 클리어 브로드캐스트
    void BroadcastFirstClear(std::shared_ptr<User> user, const std::string& stageName);

    // 희귀 아이템 획득 브로드캐스트
    void BroadcastRareItem(std::shared_ptr<User> user, const std::string& itemName);

    // 마일스톤 달성 브로드캐스트 (레벨업 등)
    void BroadcastMilestone(std::shared_ptr<User> user, const std::string& milestoneName);

    // 크루 업적 브로드캐스트
    void BroadcastCrewAchievement(const std::string& crewName, const std::string& achievement);

    // 시스템 공지 브로드캐스트
    void BroadcastSystemAlert(const std::string& message);
};
