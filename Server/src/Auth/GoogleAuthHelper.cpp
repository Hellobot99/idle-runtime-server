#include "Auth/GoogleAuthHelper.h"

#include <curl/curl.h>

#include <iostream>

namespace {

size_t WriteCallback(void* contents, size_t size, size_t nmemb, std::string* output) {
    size_t totalSize = size * nmemb;
    output->append(static_cast<char*>(contents), totalSize);
    return totalSize;
}

// 간단한 JSON 값 추출 ("key": "value" 형태에서 value 반환)
std::string ExtractJsonString(const std::string& json, const std::string& key) {
    std::string search = "\"" + key + "\"";
    size_t pos = json.find(search);
    if (pos == std::string::npos) return "";

    // "key" 뒤의 : 찾기
    pos = json.find(':', pos + search.size());
    if (pos == std::string::npos) return "";

    // 다음 " 찾기 (값 시작)
    size_t start = json.find('"', pos + 1);
    if (start == std::string::npos) return "";
    start++;

    // 닫는 " 찾기 (값 끝)
    size_t end = json.find('"', start);
    if (end == std::string::npos) return "";

    return json.substr(start, end - start);
}

}  // namespace

GoogleTokenInfo GoogleAuthHelper::VerifyIdToken(const std::string& idToken) {
    GoogleTokenInfo result;

    if (idToken.empty()) return result;

    std::string url = "https://oauth2.googleapis.com/tokeninfo?id_token=" + idToken;
    std::string response;

    CURL* curl = curl_easy_init();
    if (!curl) {
        std::cerr << "[GoogleAuth] curl_easy_init failed" << std::endl;
        return result;
    }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 5L);         // 최대 5초
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 3L);   // 연결 3초

    CURLcode res = curl_easy_perform(curl);

    if (res != CURLE_OK) {
        std::cerr << "[GoogleAuth] curl error: " << curl_easy_strerror(res) << std::endl;
        curl_easy_cleanup(curl);
        return result;
    }

    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    curl_easy_cleanup(curl);

    if (httpCode != 200) {
        std::cerr << "[GoogleAuth] Token verification failed (HTTP " << httpCode << ")" << std::endl;
        return result;
    }

    // JSON 파싱: sub, email 추출
    result.sub = ExtractJsonString(response, "sub");
    result.email = ExtractJsonString(response, "email");

    if (!result.sub.empty()) {
        result.valid = true;
    }

    return result;
}
