#pragma once
#include <memory>
#include <set>
#include <string>

#include "../../Gen/Protocol.pb.h"
#include "../../Network/ClientSession.h"

class User : public std::enable_shared_from_this<User> {
   public:
    User(uint64_t playerId, std::string nickname, std::shared_ptr<ClientSession> session)
        : playerId_(playerId), nickname_(nickname), session_(session) {}

    ~User() = default;

    uint64_t GetPlayerId() const {
        return playerId_;
    }
    std::string GetNickname() const {
        return nickname_;
    }

    void Send(uint16_t id, const google::protobuf::Message& msg) {
        if (auto session = session_.lock()) {
            session->Send(id, msg);
        }
    }

    void Disconnect() {
        if (auto session = session_.lock()) {
            session->Disconnect();
        }
    }

    void SetRoomId(int32_t roomId) {
        roomId_ = roomId;
    }

    int32_t GetRoomId() const {
        return roomId_;
    }

    void SetCrewId(int32_t id) {
        crewId_ = id;
    }

    int32_t GetCrewId() const {
        return crewId_;
    }

    uint64_t GetCredits() const {
        return credits_;
    }
    void SetCredits(uint64_t credits) {
        credits_ = credits;
    }

    bool SpendCredits(uint64_t amount) {
        if (credits_ < amount) return false;
        credits_ -= amount;
        return true;
    }

    int32_t GetCpuLevel() const {
        return cpuLevel_;
    }
    void SetCpuLevel(int32_t level) {
        cpuLevel_ = level;
    }

    int32_t GetRamLevel() const {
        return ramLevel_;
    }
    void SetRamLevel(int32_t level) {
        ramLevel_ = level;
    }

    int32_t GetNetworkLevel() const {
        return networkLevel_;
    }
    void SetNetworkLevel(int32_t level) {
        networkLevel_ = level;
    }

    // 레벨 및 경험치
    int32_t GetLevel() const {
        return level_;
    }
    void SetLevel(int32_t level) {
        level_ = level;
    }

    int64_t GetExp() const {
        return exp_;
    }
    void SetExp(int64_t exp) {
        exp_ = exp;
    }

    void AddExp(int64_t amount) {
        exp_ += amount;
    }

    // 누적 경험치 (크레딧 100당 경험치 1 지급용)
    double GetPendingExp() const {
        return pendingExp_;
    }
    void AddPendingExp(double amount) {
        pendingExp_ += amount;
    }
    void SetPendingExp(double amount) {
        pendingExp_ = amount;
    }

    // 스킬 관리
    void AddSkill(int skillId) {
        skills_.insert(skillId);
    }

    bool HasSkill(int skillId) const {
        return skills_.find(skillId) != skills_.end();
    }

    const std::set<int>& GetSkills() const {
        return skills_;
    }

    // 스킬 효과 계산 (CPU, RAM, NET에 대해 ADD와 MUL 합산)
    struct SkillBonus {
        double cpuAdd = 0.0;
        double cpuMul = 0.0;
        double ramAdd = 0.0;
        double ramMul = 0.0;
        double netAdd = 0.0;
        double netMul = 0.0;
    };

    SkillBonus CalculateSkillBonus() const;

   private:
    uint64_t playerId_;
    std::string nickname_;
    uint64_t credits_ = 100000;
    int32_t cpuLevel_ = 1;
    int32_t ramLevel_ = 1;
    int32_t networkLevel_ = 1;

    int32_t level_ = 1;
    int64_t exp_ = 0;
    double pendingExp_ = 0.0;  // 누적 경험치 (100 도달 시 1 exp 지급)

    int32_t roomId_ = 0;
    int32_t crewId_ = 0;

    // 보유 스킬 목록
    std::set<int> skills_;

    std::weak_ptr<ClientSession> session_;
};