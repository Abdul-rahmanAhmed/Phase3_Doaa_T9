#pragma once
// ---------------------------------------------------------------------------
// PasswordHasher  (EXTRA support class)
// Implements SHA-256 so User::passwordHash never stores a plain-text
// password (Security constraint 1, NFR-03).  Also used to sign QR tokens.
// ---------------------------------------------------------------------------
#include <string>

class PasswordHasher {
public:
    // Hex-encoded SHA-256 digest of `text`.
    static std::string sha256(const std::string& text);

    // Salted hash stored in User::passwordHash.
    static std::string hashPassword(const std::string& salt, const std::string& password);
};
