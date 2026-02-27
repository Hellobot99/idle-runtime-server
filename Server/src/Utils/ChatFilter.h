#pragma once
#include <string>

class ChatFilter {
public:
    // slang.csv 로드 (서버 시작 시 1회 호출)
    static void Load(const std::string& path);

    // 특수문자 제거 + 욕설 치환 (*** 로 대체)
    static std::string Filter(const std::string& msg);

private:
    static std::string StripInvalidChars(const std::string& msg);
    static std::string FilterProfanity(const std::string& msg);
};
