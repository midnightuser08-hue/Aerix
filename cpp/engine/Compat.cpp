#include "Compat.hpp"
#include "../ios/PlatformBridge.h"
#include <sys/utsname.h>
#include <sstream>
#include <algorithm>
#include <array>
#include <cstdlib>

namespace Compat {

const std::vector<Device>& devices() {
    static const std::vector<Device> d = {
        {"iPhone 13 Pro Max", {"iPhone14,3"}},
        {"iPhone SE (3-го поколения)", {"iPhone14,6"}},
        {"iPhone 14", {"iPhone14,7"}},
        {"iPhone 14 Plus", {"iPhone14,8"}},
        {"iPhone 14 Pro", {"iPhone15,2"}},
        {"iPhone 14 Pro Max", {"iPhone15,3"}},
        {"iPhone 15", {"iPhone15,4"}},
        {"iPhone 15 Plus", {"iPhone15,5"}},
        {"iPhone 15 Pro", {"iPhone16,1"}},
        {"iPhone 15 Pro Max", {"iPhone16,2"}},
        {"iPhone 16", {"iPhone17,3"}},
        {"iPhone 16 Plus", {"iPhone17,4"}},
        {"iPhone 16 Pro", {"iPhone17,1"}},
        {"iPhone 16 Pro Max", {"iPhone17,2"}},
        {"iPhone 16e", {"iPhone17,5"}},
        {"iPhone 17", {"iPhone18,3"}},
        {"iPhone 17 Pro", {"iPhone18,1"}},
        {"iPhone 17 Pro Max", {"iPhone18,2"}},
        {"iPhone Air", {"iPhone18,4"}},
        {"iPhone 17e", {"iPhone18,5"}},
        {"iPhone 18 Pro", {"iPhone19,2"}},
        {"iPhone 18 Pro Max", {"iPhone19,3", "iPhone19,7"}},
        {"iPhone Duo", {"iPhone19,4"}},
    };
    return d;
}

const std::vector<std::string>& versions() {
    static const std::vector<std::string> v = [] {
        std::vector<std::string> out;
        for (int major : {17, 18, 26}) for (int minor = 0; minor <= 7; ++minor)
            out.push_back(std::to_string(major) + "." + std::to_string(minor));
        for (auto* s : {"27.0", "27.1", "27.2", "27.2.1"}) out.push_back(s);
        return out;
    }();
    return v;
}

std::string currentMachineId() {
    utsname info{};
    uname(&info);
    return info.machine;
}

std::string currentDeviceName() {
    auto id = currentMachineId();
    for (auto& d : devices())
        if (std::find(d.ids.begin(), d.ids.end(), id) != d.ids.end()) return d.name;
    return id;
}

std::string currentOSVersion() {
    char buf[32] = {0};
    pf_system_version(buf, sizeof(buf));
    return buf;
}

namespace {
std::array<int, 3> parse(const std::string& v) {
    std::array<int, 3> r{0, 0, 0};
    std::stringstream ss(v);
    std::string part;
    int i = 0;
    while (i < 3 && std::getline(ss, part, '.')) r[i++] = std::atoi(part.c_str());
    return r;
}
bool between(std::array<int, 3> v, std::array<int, 3> lo, std::array<int, 3> hi) {
    return !(v < lo) && !(hi < v); // std::array имеет лексикографический operator<
}
}

Check run() {
    const auto id = currentMachineId();
    const auto os = currentOSVersion();
    const auto osTuple = parse(os);
    const bool deviceOk = std::any_of(devices().begin(), devices().end(), [&](const Device& d) {
        return std::find(d.ids.begin(), d.ids.end(), id) != d.ids.end();
    });
    const bool osOk = between(osTuple, {17, 0, 0}, {27, 2, 1});

    std::vector<std::string> errors;
    if (!deviceOk) errors.push_back("Несовместимое устройство: " + id);
    if (!osOk) errors.push_back("Несовместимая версия iOS: " + os);

    if (errors.empty())
        return {true, currentDeviceName() + ", iOS " + os + "\nСовместимо"};
    std::string msg;
    for (size_t i = 0; i < errors.size(); ++i) { if (i) msg += "\n"; msg += errors[i]; }
    return {false, msg};
}

} // namespace Compat
