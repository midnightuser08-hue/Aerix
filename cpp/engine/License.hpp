#pragma once
#include <string>

// Один код = одно устройство. Проверка идёт на сервере (activate.sql),
// поэтому взлом самого приложения не обходит привязку.
namespace License {
    enum class Result { Ok, UsedByOther, Invalid, NetworkError };

    std::string deviceId(); // кэшируется в Keychain через PlatformBridge
    Result activate(const std::string& code, const std::string& supabaseUrl, const std::string& supabaseKey);
}
