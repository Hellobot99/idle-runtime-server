#pragma once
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
    std::string GetNotice() const {
        return notice_;
    }
    void SetNotice(const std::string& notice) {
        notice_ = notice;
    }

    // 멤버 추가 (가입)
    void AddMember(uint64_t playerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        memberIds_.insert(playerId);
    }

    // 멤버 제거 (탈퇴/추방)
    void RemoveMember(uint64_t playerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        memberIds_.erase(playerId);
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

   private:
    int32_t crewId_;
    std::string name_;
    uint64_t leaderId_;  // 크루장 ID
    std::string notice_;  // 크루 공지사항

    std::mutex mutex_;
    std::set<uint64_t> memberIds_;  // 접속 여부 상관없이 모든 멤버의 ID
};