#pragma once
#include <memory>
#include <string>

class User;
class EconomySystem;

class AchievementSystem {
   public:
    void SetEconomySystem(EconomySystem* eco) { economySystem_ = eco; }

    // 이벤트 발생 시 호출 - 해당 trigger의 업적들을 검사하고 달성 시 보상+알림
    void OnEvent(std::shared_ptr<User> user, const std::string& eventTrigger);

    // 특정 CheckKey의 현재 값을 유저로부터 계산
    int64_t EvaluateCheckKey(std::shared_ptr<User> user, const std::string& checkKey);

   private:
    EconomySystem* economySystem_ = nullptr;
};
