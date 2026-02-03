#pragma once

#include <string>

struct GoogleTokenInfo {
    bool valid = false;
    std::string sub;    // Google 유저 고유 ID
    std::string email;
};

class GoogleAuthHelper {
   public:
    // Google tokeninfo API로 id_token 검증 후 유저 정보 반환
    // 블로킹 HTTP 호출이므로 DB 스레드에서 사용할 것
    static GoogleTokenInfo VerifyIdToken(const std::string& idToken);
};
