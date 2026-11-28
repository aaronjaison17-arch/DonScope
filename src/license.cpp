#include "license.h"
#include "config.h"
#include "util.h"
#include "widgets.h"   // ui::COL_* for the activation window theme

#include <windows.h>
#include <bcrypt.h>
#include <vector>
#include <string>
#include <cctype>
#include <ctime>
#include <cstdio>
#include <cstdlib>

#include "license_pubkey.h" // kPubKey[] / kPubKeyLen (embedded PUBLIC key)

#ifndef STATUS_SUCCESS
#define STATUS_SUCCESS ((NTSTATUS)0)
#endif
#ifndef BCRYPT_ECCPUBLIC_BLOB
#define BCRYPT_ECCPUBLIC_BLOB L"ECCPUBLICBLOB"
#endif

// ===========================================================================
// Base32 (RFC 4648, no padding) + hex helpers
// ===========================================================================
static int b32val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '2' && c <= '7') return c - '2' + 26;
    return -1;
}

static bool base32Decode(const std::string& s, std::vector<uint8_t>& out) {
    out.clear();
    uint32_t buffer = 0; int bits = 0;
    for (char c : s) {
        int v = b32val(c);
        if (v < 0) continue; // already normalized; skip anything unexpected
        buffer = (buffer << 5) | (uint32_t)v;
        bits += 5;
        if (bits >= 8) { bits -= 8; out.push_back((uint8_t)((buffer >> bits) & 0xFF)); }
    }
    return !out.empty();
}

// ===========================================================================
// CNG (bcrypt) helpers
// ===========================================================================
static bool sha256(const uint8_t* data, size_t len, uint8_t out[32]) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != STATUS_SUCCESS)
        return false;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == STATUS_SUCCESS;
    if (ok) ok = BCryptHashData(hash, (PUCHAR)data, (ULONG)len, 0) == STATUS_SUCCESS;
    if (ok) ok = BCryptFinishHash(hash, out, 32, 0) == STATUS_SUCCESS;
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

static BCRYPT_KEY_HANDLE importPublic(const uint8_t* blob, size_t len) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != STATUS_SUCCESS)
        return nullptr;
    BCRYPT_KEY_HANDLE key = nullptr;
    NTSTATUS st = BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key,
                                      (PUCHAR)blob, (ULONG)len, 0);
    BCryptCloseAlgorithmProvider(alg, 0);
    return st == STATUS_SUCCESS ? key : nullptr;
}

// ===========================================================================
// Key verification
// ===========================================================================
bool license::verify(const std::wstring& key, std::wstring& user, long long& expiry) {
    user.clear(); expiry = 0;

    // Normalize: uppercase, drop separators/whitespace.
    std::string norm;
    for (wchar_t ch : key) {
        if (ch == L'-' || ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n') continue;
        norm.push_back((char)std::toupper((unsigned char)ch));
    }
    if (norm.size() < 16) return false;

    std::vector<uint8_t> raw;
    if (!base32Decode(norm, raw)) return false;
    if (raw.size() < 64 + 8) return false; // need >=64 sig + "DS1|..|.."

    std::vector<uint8_t> payload(raw.begin(), raw.end() - 64);
    const uint8_t* sig = raw.data() + raw.size() - 64;

    uint8_t hash[32];
    if (!sha256(payload.data(), payload.size(), hash)) return false;

    BCRYPT_KEY_HANDLE k = importPublic(kPubKey, kPubKeyLen);
    if (!k) return false;
    NTSTATUS st = BCryptVerifySignature(k, nullptr, hash, 32, (PUCHAR)sig, 64, 0);
    BCryptDestroyKey(k);
    if (st != STATUS_SUCCESS) return false;

    std::string p(payload.begin(), payload.end());
    size_t p1 = p.find('|');
    size_t p2 = p.rfind('|');
    if (p1 == std::string::npos || p2 == std::string::npos || p2 <= p1) return false;
    if (p.substr(0, p1) != "DS1") return false;

    std::string name = p.substr(p1 + 1, p2 - p1 - 1);
    std::string exp  = p.substr(p2 + 1);
    if (name.empty() || name.size() > 128) return false;

    errno = 0;
    expiry = std::strtoll(exp.c_str(), nullptr, 10);
    if (expiry != 0 && (long long)std::time(nullptr) > expiry) return false; // expired

    user = utf8ToWide(name);
    return true;
}

// ===========================================================================
// Storage
// ===========================================================================
std::wstring license::licenseFilePath() {
    return appDataDir() + L"\\license.key";
}

static std::wstring readTextFile(const std::wstring& path) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return std::wstring();
    std::wstring out;
    wchar_t buf[256]; DWORD n = 0;
    while (ReadFile(h, buf, sizeof(buf), &n, nullptr) && n > 0)
        out.append(buf, n / sizeof(wchar_t));
    CloseHandle(h);
    if (!out.empty() && out.front() == 0xFEFF) out.erase(out.begin()); // strip UTF-8/16 BOM if present
    return out;
}

static bool writeTextFile(const std::wstring& path, const std::wstring& text) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    BOOL ok = WriteFile(h, text.data(), (DWORD)(text.size() * sizeof(wchar_t)), &written, nullptr);
    CloseHandle(h);
    return ok && written == text.size() * sizeof(wchar_t);
}

bool license::isActivated(std::wstring* userName) {
    std::wstring key = readTextFile(licenseFilePath());
    if (key.empty()) return false;
    std::wstring u; long long e = 0;
    if (!verify(key, u, e)) return false;
    if (userName) *userName = u;
    return true;
}

bool license::storeKey(const std::wstring& key) {
    return writeTextFile(licenseFilePath(), key);
}

// ===========================================================================
// Activation window
// ===========================================================================
enum {
    ACT_EDIT = 1001,
    ACT_ACTIVATE = 1002,
    ACT_EXIT = 1003,
};

static const wchar_t* kActClass = L"DonScopeActivation";

struct ActCtx {
    HINSTANCE hInst;
    HWND edit = nullptr;
    HWND status = nullptr;
    bool done = false;
    bool success = false;
};

static LRESULT CALLBACK ActProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = (ActCtx*)GetWindowLongPtrW(h, GWLP_USERDATA);
    switch (msg) {
        case WM_CREATE:
            return 0;
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id == ACT_ACTIVATE) {
                wchar_t key[1024] = L"";
                GetWindowTextW(ctx->edit, key, 1024);
                std::wstring u; long long e = 0;
                if (!key[0]) {
                    SetWindowTextW(ctx->status, L"Please paste your license key.");
                } else if (license::verify(key, u, e)) {
                    license::storeKey(key);
                    ctx->success = true; ctx->done = true;
                    DestroyWindow(h);
                } else {
                    SetWindowTextW(ctx->status,
                        L"That key is invalid or has expired. Check for typos and try again.");
                }
            } else if (id == ACT_EXIT || id == IDCANCEL) {
                ctx->success = false; ctx->done = true;
                DestroyWindow(h);
            }
            return 0;
        }
        case WM_CLOSE:
            ctx->success = false; ctx->done = true;
            DestroyWindow(h);
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static bool showActivation(HINSTANCE hInst) {
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = ActProc;
    wc.hInstance = hInst;
    wc.lpszClassName = kActClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc); // ignore "already registered"

    ActCtx ctx; ctx.hInst = hInst;

    HWND w = CreateWindowExW(0, kActClass, L"Activate DonScope",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 460, 300, nullptr, nullptr, hInst, nullptr);
    if (!w) return false;
    SetWindowLongPtrW(w, GWLP_USERDATA, (LONG_PTR)&ctx);

    HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style,
                  int x, int y, int ww, int hh, int id) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                                 x, y, ww, hh, w, (HMENU)(INT_PTR)id, hInst, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
        return c;
    };

    mk(L"STATIC", L"Enter the license key you received after purchase.",
       0, 20, 18, 420, 20, 0);
    ctx.edit = mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 20, 46, 420, 26, ACT_EDIT);
    ctx.status = mk(L"STATIC", L"", 0, 20, 80, 420, 40, 0);
    mk(L"BUTTON", L"Activate", BS_DEFPUSHBUTTON, 20, 220, 120, 32, ACT_ACTIVATE);
    mk(L"BUTTON", L"Exit", 0, 150, 220, 120, 32, ACT_EXIT);
    mk(L"STATIC",
       L"DonScope is licensed per user. To purchase a key, contact the reseller "
       L"you bought DonScope from.",
       0, 20, 140, 420, 60, 0);

    SetFocus(ctx.edit);
    ShowWindow(w, SW_SHOW);
    UpdateWindow(w);

    MSG msg;
    while (IsWindow(w) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.hwnd == ctx.edit && msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            SendMessageW(w, WM_COMMAND, MAKEWPARAM(ACT_ACTIVATE, 0), 0);
            continue;
        }
        if (!IsDialogMessageW(w, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return ctx.success;
}

bool license::ensureActivated(HINSTANCE hInst) {
    if (isActivated(nullptr)) return true;
    return showActivation(hInst);
}