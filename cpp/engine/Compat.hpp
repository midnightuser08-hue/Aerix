#pragma once
#include <string>
#include <vector>

// Та же таблица совместимости, что была в SwiftUI-версии (SettingsView.patch),
// просто перенесённая на чистый C++. Устройство — POSIX uname(), версия iOS —
// единственный вызов в PlatformBridge (UIDevice.systemVersion).
namespace Compat {
    struct Device { std::string name; std::vector<std::string> ids; };

    const std::vector<Device>& devices();
    const std::vector<std::string>& versions();

    std::string currentMachineId();      // напр. "iPhone16,1"
    std::string currentDeviceName();     // имя из devices() или сам id, если не найден
    std::string currentOSVersion();      // "27.2.1" через PlatformBridge

    struct Check { bool ok; std::string message; };
    Check run(); // имитация проверки совместимости (как было — без реального патча)
}
