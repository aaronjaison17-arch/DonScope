#pragma once
#include <string>
#include <windows.h>

// Offline license-key support (ECDSA P-256 / SHA-256 via Windows CNG).
//
// A key is a base32 string that encodes:  "DS1|<name>|<expiry>"  followed by a
// 64-byte raw ECDSA signature over that payload. The client embeds only the
// PUBLIC key (src/license_pubkey.h); the matching PRIVATE key lives in the
// seller's keygen tool and is never shipped.
namespace license {

// Verify a key string. On success returns true and fills the buyer name and the
// expiry (unix seconds; 0 = perpetual). Returns false if malformed, the
// signature does not match, the product tag is wrong, or the key is expired.
bool verify(const std::wstring& key, std::wstring& user, long long& expiry);

// Full path to the stored license file (%APPDATA%\DonScope\license.key).
std::wstring licenseFilePath();

// True when a stored key exists, verifies, and is not expired.
bool isActivated(std::wstring* userName = nullptr);

// Persist a (already verified) key to disk. Returns false on I/O failure.
bool storeKey(const std::wstring& key);

// Ensure the app is activated, showing the activation window when needed.
// Returns true to continue startup, false if the user chose to exit.
bool ensureActivated(HINSTANCE hInst);

} // namespace license