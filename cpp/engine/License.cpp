#include "License.hpp"
#include "../ios/PlatformBridge.h"
#include <cstring>

namespace {
// Экранирование для JSON-строки (коды и UUID не содержат спецсимволов,
// но код может быть вставлен пользователем вручную — перестрахуемся).
std::string jsonEscape(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (char c : s) {
        if (c == '"' || c == '\\') r += '\\';
        r += c;
    }
    return r;
}
}

namespace License {

std::string deviceId() {
    char buf[64] = {0};
    pf_get_device_id(buf, sizeof(buf));
    return buf;
}

Result activate(const std::string& code, const std::string& supabaseUrl, const std::string& supabaseKey) {
    const std::string url = supabaseUrl + "/rest/v1/rpc/activate";
    const std::string body = "{\"p_code\":\"" + jsonEscape(code) + "\",\"p_device\":\"" + jsonEscape(deviceId()) + "\"}";

    char response[256] = {0};
    if (!pf_http_post_json(url.c_str(), supabaseKey.c_str(), body.c_str(), response, sizeof(response)))
        return Result::NetworkError;

    // Ответ — JSON-строка в кавычках: "ok" / "used" / "invalid".
    std::string r = response;
    if (r.find("\"ok\"") != std::string::npos) return Result::Ok;
    if (r.find("\"used\"") != std::string::npos) return Result::UsedByOther;
    return Result::Invalid;
}

} // namespace License
