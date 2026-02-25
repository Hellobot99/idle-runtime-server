#pragma once
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>

#include "../../Gen/Protocol.pb.h"
#include "UserManager.h"

class Crew {
   public:
    Crew(int32_t crewId, std::string name, uint64_t leaderId)
        : crewId_(crewId), name_(name), leaderId_(leaderId), notice_("") {
        // 생성 시 리더는 자동으로 멤버에 추가
        memberIds_.insert(leaderId);
        memberRoles_[leaderId] = Protocol::ROLE_MASTER;
        memberInfoCache_[leaderId] = {leaderId, "", 0, 0};
    }
    ~Crew() = default;

    int32_t GetCrewId() const {
        return crewId_;
    }
    std::string GetName() const {
        return name_;
    }
    uint64_t GetLeaderId() const {
        return leaderId_;
    }
    void SetLeaderId(uint64_t leaderId) {
        leaderId_ = leaderId;
    }
    std::string GetLeaderName() const {
        return leaderName_;
    }
    void SetLeaderName(const std::string& name) {
        leaderName_ = name;
    }
    std::string GetNotice() const {
        return notice_;
    }
    void SetNotice(const std::string& notice) {
        notice_ = notice;
    }

    // 멤버 캐시 정보
    struct MemberInfo {
        uint64_t playerId;
        std::string nickname;
        int32_t level = 0;
        int32_t infamyLevel = 0;
    };

    // 멤버 추가 (가입)
    void AddMember(uint64_t playerId, Protocol::CrewRole role = Protocol::ROLE_MEMBER,
                   const std::string& nickname = "", int32_t level = 0, int32_t infamyLevel = 0) {
        std::lock_guard<std::mutex> lock(mutex_);
        memberIds_.insert(playerId);
        memberRoles_[playerId] = role;
        memberInfoCache_[playerId] = {playerId, nickname, level, infamyLevel};
    }

    // 멤버 제거 (탈퇴/추방)
    void RemoveMember(uint64_t playerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        memberIds_.erase(playerId);
        memberRoles_.erase(playerId);
        memberInfoCache_.erase(playerId);
    }

    // 멤버 캐시 업데이트 (레벨업/닉변 시)
    void UpdateMemberInfo(uint64_t playerId, const std::string& nickname, int32_t level, int32_t infamyLevel) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = memberInfoCache_.find(playerId);
        if (it != memberInfoCache_.end()) {
            it->second.nickname = nickname;
            it->second.level = level;
            it->second.infamyLevel = infamyLevel;
        }
    }

    // 멤버 캐시 가져오기
    MemberInfo GetMemberInfo(uint64_t playerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = memberInfoCache_.find(playerId);
        if (it != memberInfoCache_.end()) return it->second;
        return {playerId, "", 0, 0};
    }

    // 멤버인지 확인
    bool IsMember(uint64_t playerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        return memberIds_.find(playerId) != memberIds_.end();
    }

    int GetMemberCount() {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<int>(memberIds_.size());
    }

    // 멤버 ID 목록 가져오기
    std::vector<uint64_t> GetMemberIds() {
        std::lock_guard<std::mutex> lock(mutex_);
        return std::vector<uint64_t>(memberIds_.begin(), memberIds_.end());
    }

    // 정원 제한: 기본 20명 + 레벨당 5명
    int GetMaxMemberCount() const {
        return 20 + (crewLevel_ - 1) * 5;
    }

    // 역할 관리
    Protocol::CrewRole GetMemberRole(uint64_t playerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = memberRoles_.find(playerId);
        if (it != memberRoles_.end()) return it->second;
        return Protocol::ROLE_NONE;
    }

    void SetMemberRole(uint64_t playerId, Protocol::CrewRole role) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (memberIds_.count(playerId) > 0) {
            memberRoles_[playerId] = role;
        }
    }

    bool IsLeaderOrSubMaster(uint64_t playerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = memberRoles_.find(playerId);
        if (it == memberRoles_.end()) return false;
        return it->second == Protocol::ROLE_MASTER || it->second == Protocol::ROLE_SUB_MASTER;
    }

    // 가입 신청 관리
    struct PendingInfo {
        uint64_t playerId;
        std::string nickname;
        int32_t level;
        int32_t infamyLevel;
    };

    bool AddPendingRequest(uint64_t playerId, const std::string& nickname = "",
                           int32_t level = 0, int32_t infamyLevel = 0) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (pendingRequests_.count(playerId) > 0) return false;
        pendingRequests_[playerId] = {playerId, nickname, level, infamyLevel};
        return true;
    }

    void RemovePendingRequest(uint64_t playerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        pendingRequests_.erase(playerId);
    }

    bool HasPendingRequest(uint64_t playerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        return pendingRequests_.count(playerId) > 0;
    }

    std::vector<PendingInfo> GetPendingRequests() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<PendingInfo> result;
        for (const auto& [id, info] : pendingRequests_) {
            result.push_back(info);
        }
        return result;
    }

    // [핵심] 크루원 전체에게 패킷 전송 (접속한 사람에게만)
    void Broadcast(uint16_t id, const google::protobuf::Message& msg, UserManager* userManager) {
        std::lock_guard<std::mutex> lock(mutex_);

        for (uint64_t playerId : memberIds_) {
            // UserManager에게 접속 여부 확인
            auto user = userManager->FindUser(playerId);
            if (user) {
                user->Send(id, msg);
            }
        }
    }

    // ===== 크루 레벨/경험치/기부 시스템 =====
    static constexpr int32_t MAX_CREW_LEVEL = 10;

    int32_t GetCrewLevel() const { return crewLevel_; }
    void SetCrewLevel(int32_t level) { crewLevel_ = level; }

    int64_t GetCrewExp() const { return crewExp_; }
    void SetCrewExp(int64_t exp) { crewExp_ = exp; }

    int64_t GetTotalDonations() const { return totalDonations_; }
    void SetTotalDonations(int64_t total) { totalDonations_ = total; }

    // 기부 처리: 경험치 추가 + 레벨업 체크, 레벨업 횟수 반환
    int32_t AddDonation(int64_t amount) {
        if (crewLevel_ >= MAX_CREW_LEVEL) return 0;

        crewExp_ += amount;
        totalDonations_ += amount;

        int32_t levelUps = 0;
        while (crewLevel_ < MAX_CREW_LEVEL && crewExp_ >= GetExpToNext()) {
            crewExp_ -= GetExpToNext();
            crewLevel_++;
            levelUps++;
        }
        if (crewLevel_ >= MAX_CREW_LEVEL) crewExp_ = 0;
        return levelUps;
    }

    // 다음 레벨까지 필요 경험치: level * (level + 1) * 5000
    int64_t GetExpToNext() const {
        return static_cast<int64_t>(crewLevel_) * (crewLevel_ + 1) * 5000;
    }

    // 크루 버프 계산 (레벨 기반)
    Protocol::CrewBuffInfo CalculateBuffs() const {
        Protocol::CrewBuffInfo buffs;
        buffs.set_hacking_speed_bonus(std::min(crewLevel_ * 0.05, 0.50));
        buffs.set_cps_bonus(std::min(crewLevel_ * 0.03, 0.30));
        buffs.set_credit_bonus(crewLevel_ * 0.02);
        buffs.set_drop_rate_bonus(crewLevel_ * 0.01);
        return buffs;
    }

   private:
    int32_t crewId_;
    std::string name_;
    uint64_t leaderId_;  // 크루장 ID
    std::string leaderName_;  // 크루장 닉네임 캐시
    std::string notice_;  // 크루 공지사항

    std::mutex mutex_;
    std::set<uint64_t> memberIds_;  // 접속 여부 상관없이 모든 멤버의 ID
    std::map<uint64_t, Protocol::CrewRole> memberRoles_;  // 멤버별 역할
    std::map<uint64_t, MemberInfo> memberInfoCache_;  // 멤버 정보 캐시 (오프라인 포함)
    std::map<uint64_t, PendingInfo> pendingRequests_;  // 가입 신청 대기 목록

    // 크루 레벨/경험치/기부
    int32_t crewLevel_ = 1;
    int64_t crewExp_ = 0;
    int64_t totalDonations_ = 0;
};