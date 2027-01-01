#include "Console.hpp"

namespace Console {

Kind kindOf(const std::string& t) {
    if (t.rfind("[!!]", 0) == 0) return Kind::Bad;
    if (t.rfind("[warn]", 0) == 0) return Kind::Warn;
    if (t.rfind("[ok]", 0) == 0) return Kind::Ok;
    if (!t.empty() && t[0] == '$') return Kind::Cmd;
    return Kind::Info;
}

const std::vector<Line>& lines() {
    static const std::vector<Line> l = [] {
        static const char* raw[] = {
            "$ aerix-core --target com.netease.sa --mode patch",
            "[ok] attaching to process... pid 0x4e21",
            "[ok] resolving symbols: libsystem_kernel.dylib",
            "[warn] kASLR slide: 0xffffff8012a00000",
            "[ok] mapping IOSurface region (4096 objects)",
            "[ok] heap groom complete",
            "[!!] leaking kernel task port",
            "$ patch amfi_trust_cache --allow-unsigned",
            "[ok] platform_policy bypass confirmed",
            "[ok] sandbox profile: unrestricted",
            "$ remount / -o rw,nosuid",
            "[ok] filesystem: writable",
            "$ inject aerix.dylib -> Standoff2",
            "[ok] hook: anti_cheat_validate()",
            "[ok] hook: hwid_signature_check()",
            "[ok] spoofing device signature",
            "[warn] entitlements resigned (ad-hoc)",
            "[ok] integrity check: passed",
            "== aerix patch complete (demo, визуал) ==",
        };
        std::vector<Line> v;
        for (auto* s : raw) v.push_back({s, kindOf(s)});
        return v;
    }();
    return l;
}

} // namespace Console
