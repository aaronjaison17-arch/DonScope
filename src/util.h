#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <windows.h>

inline std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

inline std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

inline uint32_t packColor(uint8_t r, uint8_t g, uint8_t b) {
    return (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
}
inline void unpackColor(uint32_t c, uint8_t& r, uint8_t& g, uint8_t& b) {
    r = (uint8_t)((c >> 16) & 0xFF);
    g = (uint8_t)((c >> 8) & 0xFF);
    b = (uint8_t)(c & 0xFF);
}

struct MonitorInfo {
    HMONITOR hmon = nullptr;
    RECT rc{};
    bool primary = false;
};

// Returns monitors in EnumDisplayMonitors order. Index 0 is guaranteed to be
// the primary monitor when one exists. All consumers (settings, overlay) use
// this single source so monitorIndex always refers to the same display.
inline std::vector<MonitorInfo> enumerateMonitors() {
    std::vector<MonitorInfo> mons;
    auto cb = [](HMONITOR mon, HDC, LPRECT, LPARAM lp) -> BOOL {
        auto& v = *reinterpret_cast<std::vector<MonitorInfo>*>(lp);
        MONITORINFO mi{ sizeof(mi) };
        if (GetMonitorInfoW(mon, &mi)) {
            MonitorInfo info;
            info.hmon = mon;
            info.rc = mi.rcMonitor;
            info.primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
            v.push_back(info);
        }
        return TRUE;
    };
    EnumDisplayMonitors(nullptr, nullptr, cb, reinterpret_cast<LPARAM>(&mons));

    // Guarantee primary is index 0 for stable addressing.
    for (size_t i = 0; i < mons.size(); ++i) {
        if (mons[i].primary) {
            if (i != 0) std::swap(mons[0], mons[i]);
            break;
        }
    }
    return mons;
}

// Returns the DPI scaling factor (1.0f = 96 DPI) for the given window.
inline float dpiScaleForWindow(HWND hwnd) {
    UINT dpi = 96;
#if (_WIN32_WINNT >= _WIN32_WINNT_WINBLUE)
    if (auto fn = (UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")) {
        dpi = fn(hwnd);
    }
#endif
    return dpi / 96.0f;
}

// Retrieves the full path of the module (exe) using a dynamically sized buffer.
inline std::wstring moduleFileName(HMODULE hmod = nullptr) {
    wchar_t buf[MAX_PATH];
    DWORD n = GetModuleFileNameW(hmod, buf, (DWORD)std::size(buf));
    if (n == 0 || n == (DWORD)std::size(buf)) {
        // Buffer too small; grow until it fits.
        DWORD cap = MAX_PATH * 2;
        std::wstring grown;
        for (;;) {
            grown.resize(cap);
            n = GetModuleFileNameW(hmod, &grown[0], cap);
            if (n == 0) return std::wstring();
            if (n < cap) { grown.resize(n); return grown; }
            cap *= 2;
        }
    }
    return std::wstring(buf, n);
}