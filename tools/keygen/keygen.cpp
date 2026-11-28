// DonScope key generator / minter (SELLER TOOL - never distribute).
//
// Uses Windows CNG (ECDSA P-256 + SHA-256). No third-party dependencies.
//
// Usage:
//   keygen gen [outdir]
//       Generate a new P-256 keypair. Writes <outdir>/private_key.hex (KEEP
//       SECRET) and <outdir>/public_key.hex, and prints a ready-to-paste C
//       initializer for src/license_pubkey.h.
//
//   keygen mint <private_key.hex> "<Buyer Name>" <days>
//       Print a license key for the buyer. <days> = validity in days (0 = never
//       expires). Email the printed key to the buyer.
//
//   keygen pub <private_key.hex>
//       Print the matching public key blob as a C initializer.

#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <fstream>
#include <ctime>
#include <cstdlib>

#ifndef STATUS_SUCCESS
#define STATUS_SUCCESS ((NTSTATUS)0)
#endif

// Some SDK headers omit the ECDSA blob-type string constants; define fallbacks.
#ifndef BCRYPT_ECDSA_PUBLIC_BLOB
#define BCRYPT_ECDSA_PUBLIC_BLOB L"ECDSAPUBLICBLOB"
#endif
#ifndef BCRYPT_ECCPRIVATE_BLOB
#define BCRYPT_ECCPRIVATE_BLOB L"ECCPRIVATEBLOB"
#endif
#ifndef BCRYPT_ECCPUBLIC_BLOB
#define BCRYPT_ECCPUBLIC_BLOB L"ECCPUBLICBLOB"
#endif

static bool sha256(const uint8_t* data, size_t len, uint8_t out[32]) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != STATUS_SUCCESS) return false;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == STATUS_SUCCESS;
    if (ok) ok = BCryptHashData(hash, (PUCHAR)data, (ULONG)len, 0) == STATUS_SUCCESS;
    if (ok) ok = BCryptFinishHash(hash, out, 32, 0) == STATUS_SUCCESS;
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

static const char* kB32 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

static std::string base32Encode(const std::vector<uint8_t>& in) {
    std::string out;
    uint32_t buffer = 0; int bits = 0;
    for (uint8_t b : in) {
        buffer = (buffer << 8) | b; bits += 8;
        while (bits >= 5) { bits -= 5; out.push_back(kB32[(buffer >> bits) & 0x1F]); }
    }
    if (bits > 0) out.push_back(kB32[(buffer << (5 - bits)) & 0x1F]);
    return out;
}

static int b32val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '2' && c <= '7') return c - '2' + 26;
    return -1;
}

// Mirror of the client's base32 decoder (used for the mint roundtrip check).
static bool base32Decode(const std::string& s, std::vector<uint8_t>& out) {
    out.clear();
    uint32_t buffer = 0; int bits = 0;
    for (char c : s) {
        int v = b32val(c);
        if (v < 0) continue;
        buffer = (buffer << 5) | (uint32_t)v; bits += 5;
        if (bits >= 8) { bits -= 8; out.push_back((uint8_t)((buffer >> bits) & 0xFF)); }
    }
    return !out.empty();
}

static std::string groupKey(const std::string& b32) {
    std::string out;
    for (size_t i = 0; i < b32.size(); ++i) {
        if (i && i % 5 == 0) out.push_back('-');
        out.push_back(b32[i]);
    }
    return out;
}

static std::string hexEncode(const uint8_t* p, size_t n) {
    static const char* h = "0123456789abcdef";
    std::string s; s.reserve(n * 2);
    for (size_t i = 0; i < n; ++i) { s.push_back(h[p[i] >> 4]); s.push_back(h[p[i] & 0xF]); }
    return s;
}

static bool hexDecode(const std::string& s, std::vector<uint8_t>& out) {
    auto v = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    out.clear();
    if (s.size() % 2) return false;
    for (size_t i = 0; i < s.size(); i += 2) {
        int hi = v(s[i]), lo = v(s[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.push_back((uint8_t)((hi << 4) | lo));
    }
    return true;
}

static bool readHex(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path);
    if (!f) { fprintf(stderr, "error: cannot open %s\n", path.c_str()); return false; }
    std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return hexDecode(s, out);
}

static void printPubInit(const std::vector<uint8_t>& pub) {
    printf("// BCRYPT_ECCPUBLIC_BLOB (%zu bytes) - paste into src/license_pubkey.h\n", pub.size());
    printf("static const uint8_t kPubKey[] = {\n    ");
    for (size_t i = 0; i < pub.size(); ++i) {
        printf("0x%02X,", pub[i]);
        if ((i & 15) == 15) printf("\n    "); else printf(" ");
    }
    printf("\n};\nstatic const size_t kPubKeyLen = sizeof(kPubKey);\n");
}

static int cmdGen(const std::string& dir) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != STATUS_SUCCESS) {
        fprintf(stderr, "error: BCryptOpenAlgorithmProvider failed\n"); return 1;
    }
    BCRYPT_KEY_HANDLE key = nullptr;
    if (BCryptGenerateKeyPair(alg, &key, 256, 0) != STATUS_SUCCESS ||
        BCryptFinalizeKeyPair(key, 0) != STATUS_SUCCESS) {
        fprintf(stderr, "error: key generation failed\n"); BCryptCloseAlgorithmProvider(alg, 0); return 1;
    }

    auto exportBlob = [&](const wchar_t* type) -> std::vector<uint8_t> {
        ULONG cb = 0;
        NTSTATUS s1 = BCryptExportKey(key, nullptr, type, nullptr, 0, &cb, 0);
        if (s1 != STATUS_SUCCESS || cb == 0) {
            fprintf(stderr, "export %ls failed: 0x%08lX (cb=%lu)\n", type, (unsigned long)s1, cb);
            return {};
        }
        std::vector<uint8_t> buf(cb);
        NTSTATUS s2 = BCryptExportKey(key, nullptr, type, buf.data(), cb, &cb, 0);
        if (s2 != STATUS_SUCCESS) { fprintf(stderr, "export2 %ls failed: 0x%08lX\n", type, (unsigned long)s2); return {}; }
        buf.resize(cb);
        return buf;
    };

    std::vector<uint8_t> pub = exportBlob(BCRYPT_ECCPUBLIC_BLOB);
    std::vector<uint8_t> priv = exportBlob(BCRYPT_ECCPRIVATE_BLOB);
    BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(alg, 0);

    std::string pubPath = dir + "public_key.hex";
    std::string privPath = dir + "private_key.hex";
    { std::ofstream f(pubPath);  f << hexEncode(pub.data(), pub.size()); }
    { std::ofstream f(privPath); f << hexEncode(priv.data(), priv.size()); }

    printf("[ok] wrote %s\n", privPath.c_str());
    printf("[ok] wrote %s\n", pubPath.c_str());
    printf("\nKEEP private_key.hex SECRET. Never ship it.\n\n");
    printPubInit(pub);
    return 0;
}

static int cmdMint(const std::string& privPath, const std::string& name, long long days) {
    std::vector<uint8_t> priv;
    if (!readHex(privPath, priv)) return 1;

    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != STATUS_SUCCESS) {
        fprintf(stderr, "error: BCryptOpenAlgorithmProvider failed\n"); return 1;
    }
    BCRYPT_KEY_HANDLE key = nullptr;
    NTSTATUS st = BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPRIVATE_BLOB, &key,
                                      priv.data(), (ULONG)priv.size(), 0);
    if (st != STATUS_SUCCESS) { fprintf(stderr, "error: import private key failed\n"); BCryptCloseAlgorithmProvider(alg, 0); return 1; }

    long long expiry = days > 0 ? (long long)time(nullptr) + days * 86400LL : 0;
    std::string payload = "DS1|" + name + "|" + std::to_string(expiry);

    uint8_t hash[32];
    if (!sha256((const uint8_t*)payload.data(), payload.size(), hash)) {
        fprintf(stderr, "error: hash failed\n"); BCryptDestroyKey(key); BCryptCloseAlgorithmProvider(alg, 0); return 1;
    }
    ULONG cb = 0;
    BCryptSignHash(key, nullptr, hash, 32, nullptr, 0, &cb, 0);
    std::vector<uint8_t> sig(cb);
    st = BCryptSignHash(key, nullptr, hash, 32, sig.data(), cb, &cb, 0);
    if (st != STATUS_SUCCESS) { fprintf(stderr, "error: sign failed\n"); BCryptDestroyKey(key); BCryptCloseAlgorithmProvider(alg, 0); return 1; }
    sig.resize(cb);

    // Self-check: export the public key and verify the signature (mirrors the
    // client). Prints PASS/FAIL to stderr so minting problems are obvious.
    {
        ULONG pcb = 0;
        BCryptExportKey(key, nullptr, BCRYPT_ECCPUBLIC_BLOB, nullptr, 0, &pcb, 0);
        std::vector<uint8_t> pub(pcb);
        BCryptExportKey(key, nullptr, BCRYPT_ECCPUBLIC_BLOB, pub.data(), pcb, &pcb, 0);
        pub.resize(pcb);
        BCRYPT_KEY_HANDLE vk = nullptr;
        NTSTATUS vs = BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPUBLIC_BLOB, &vk, pub.data(), (ULONG)pub.size(), 0);
        bool ok = (vs == STATUS_SUCCESS) &&
                  (BCryptVerifySignature(vk, nullptr, hash, 32, sig.data(), (ULONG)sig.size(), 0) == STATUS_SUCCESS);
        if (vk) BCryptDestroyKey(vk);
        fprintf(stderr, "[selftest] sign/verify roundtrip: %s\n", ok ? "PASS" : "FAIL");
    }
    BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(alg, 0);

    std::vector<uint8_t> blob(payload.begin(), payload.end());
    blob.insert(blob.end(), sig.begin(), sig.end());

    std::string keyStr = groupKey(base32Encode(blob));
    {
        std::string flat;
        for (char c : keyStr) if (c != '-') flat.push_back(c);
        std::vector<uint8_t> back;
        base32Decode(flat, back);
        fprintf(stderr, "[selftest] base32 roundtrip: %s (%zu vs %zu bytes)\n",
                (back == blob) ? "PASS" : "FAIL", back.size(), blob.size());
    }
    printf("%s\n", keyStr.c_str());
    return 0;
}

static int cmdPub(const std::string& privPath) {
    std::vector<uint8_t> priv;
    if (!readHex(privPath, priv)) return 1;
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != STATUS_SUCCESS) return 1;
    BCRYPT_KEY_HANDLE key = nullptr;
    if (BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPRIVATE_BLOB, &key, priv.data(), (ULONG)priv.size(), 0) != STATUS_SUCCESS) {
        fprintf(stderr, "error: import failed\n"); BCryptCloseAlgorithmProvider(alg, 0); return 1;
    }
    ULONG cb = 0;
    BCryptExportKey(key, nullptr, BCRYPT_ECCPUBLIC_BLOB, nullptr, 0, &cb, 0);
    std::vector<uint8_t> pub(cb);
    BCryptExportKey(key, nullptr, BCRYPT_ECCPUBLIC_BLOB, pub.data(), cb, &cb, 0);
    pub.resize(cb);
    BCryptDestroyKey(key);
    BCryptCloseAlgorithmProvider(alg, 0);
    printPubInit(pub);
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("DonScope keygen\n\n"
               "  keygen gen [outdir]\n"
               "  keygen mint <private_key.hex> \"<Buyer Name>\" <days>\n"
               "  keygen pub <private_key.hex>\n");
        return 0;
    }
    std::string cmd = argv[1];
    if (cmd == "gen")  return cmdGen(argc >= 3 ? argv[2] : "");
    if (cmd == "mint" && argc >= 5) return cmdMint(argv[2], argv[3], std::strtoll(argv[4], nullptr, 10));
    if (cmd == "pub"  && argc >= 3) return cmdPub(argv[2]);
    fprintf(stderr, "error: invalid arguments\n");
    return 1;
}