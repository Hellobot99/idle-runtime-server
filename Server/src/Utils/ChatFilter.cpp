#include "ChatFilter.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <vector>

static std::vector<std::string> s_profanityList;

// slang.csv 파싱: 각 행은 "word", 형식
void ChatFilter::Load(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[ChatFilter] Warning: " << path << " not found. Profanity filter disabled." << std::endl;
        return;
    }

    std::string line;
    std::getline(file, line);  // 헤더("slang,") 스킵

    while (std::getline(file, line)) {
        // Windows 줄바꿈(\r\n) 처리
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        // 앞뒤 따옴표, 쉼표 제거
        std::string word = line;
        if (!word.empty() && word.front() == '"') word.erase(0, 1);
        if (!word.empty() && word.back() == ',') word.pop_back();
        if (!word.empty() && word.back() == '"') word.pop_back();

        if (!word.empty()) {
            s_profanityList.push_back(word);
        }
    }

    std::cout << "[ChatFilter] Loaded " << s_profanityList.size() << " slang words from " << path << std::endl;
}

// UTF-8 한 글자 디코딩, i를 다음 글자 위치로 이동
static uint32_t DecodeUtf8(const std::string& s, size_t& i) {
    unsigned char c = static_cast<unsigned char>(s[i]);

    if (c < 0x80) {
        i++;
        return c;
    }

    uint32_t cp = 0;
    if (c < 0xE0) {
        cp = (c & 0x1F) << 6 | (static_cast<unsigned char>(s[i + 1]) & 0x3F);
        i += 2;
    } else if (c < 0xF0) {
        cp = (c & 0x0F) << 12 | (static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6 |
             (static_cast<unsigned char>(s[i + 2]) & 0x3F);
        i += 3;
    } else {
        cp = (c & 0x07) << 18 | (static_cast<unsigned char>(s[i + 1]) & 0x3F) << 12 |
             (static_cast<unsigned char>(s[i + 2]) & 0x3F) << 6 |
             (static_cast<unsigned char>(s[i + 3]) & 0x3F);
        i += 4;
    }
    return cp;
}

static bool IsAllowedAscii(char c) {
    if (std::isalnum(static_cast<unsigned char>(c))) return true;
    static const std::string ALLOWED_PUNCT = " .!?~-(),'\"";
    return ALLOWED_PUNCT.find(c) != std::string::npos;
}

static bool IsAllowedCodepoint(uint32_t cp) {
    if (cp < 0x80) return IsAllowedAscii(static_cast<char>(cp));
    if (cp >= 0xAC00 && cp <= 0xD7A3) return true;  // 한글 음절
    if (cp >= 0x1100 && cp <= 0x11FF) return true;  // 한글 자모
    if (cp >= 0x3130 && cp <= 0x318F) return true;  // 호환 자모 (ㄱㄴㄷ...)
    return false;
}

std::string ChatFilter::StripInvalidChars(const std::string& msg) {
    std::string result;
    result.reserve(msg.size());

    size_t i = 0;
    while (i < msg.size()) {
        size_t start = i;
        uint32_t cp = DecodeUtf8(msg, i);
        if (IsAllowedCodepoint(cp)) {
            result.append(msg, start, i - start);
        }
    }
    return result;
}

std::string ChatFilter::FilterProfanity(const std::string& msg) {
    std::string result = msg;

    for (const auto& word : s_profanityList) {
        bool isAscii = true;
        for (char c : word) {
            if (static_cast<unsigned char>(c) >= 0x80) {
                isAscii = false;
                break;
            }
        }

        if (isAscii) {
            // 영어: 대소문자 구분 없이 검색
            std::string lower = result;
            std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
            std::string lowerWord = word;
            std::transform(lowerWord.begin(), lowerWord.end(), lowerWord.begin(), ::tolower);

            size_t pos = 0;
            while ((pos = lower.find(lowerWord, pos)) != std::string::npos) {
                result.replace(pos, word.size(), "***");
                lower.replace(pos, lowerWord.size(), "***");
                pos += 3;
            }
        } else {
            // 한국어: 그대로 검색
            size_t pos = 0;
            while ((pos = result.find(word, pos)) != std::string::npos) {
                result.replace(pos, word.size(), "***");
                pos += 3;
            }
        }
    }
    return result;
}

std::string ChatFilter::Filter(const std::string& msg) {
    return FilterProfanity(StripInvalidChars(msg));
}
