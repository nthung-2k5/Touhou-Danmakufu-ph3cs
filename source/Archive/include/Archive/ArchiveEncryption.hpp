#pragma once
#include <sodium.h>

namespace danmakufu {
// Fixed-size constants that mirror libsodium values.
// Defined here so headers that include this file do not require sodium.h.
constexpr size_t ARCHIVE_SALT_SIZE = 16;  // == crypto_secretbox_KEYBYTES used as BLAKE2b key
constexpr size_t ARCHIVE_NONCE_SIZE = 24; // == crypto_secretbox_NONCEBYTES
constexpr size_t ARCHIVE_KEY_SIZE = 32;   // == crypto_secretbox_KEYBYTES / crypto_kdf_KEYBYTES
constexpr size_t ARCHIVE_MAC_SIZE = 16;   // == crypto_secretbox_MACBYTES

class ArchiveEncryption {
public:
  static constexpr auto HEADER_ARCHIVEFILE = "DNHA3\0\0\0";
  static constexpr auto ARCHIVE_ENCRYPTION_KEY = "Mima for Touhou 18";

  // Call once at engine startup; wraps sodium_init().
  // TODO: call ArchiveEncryption::Init() in Application::Initialize() (or DxWindow startup)
  static bool init() { return sodium_init() >= 0; }

  // Derive master key from password + salt using BLAKE2b.
  // key   : output buffer of ARCHIVE_KEY_SIZE bytes
  // salt  : input  buffer of ARCHIVE_SALT_SIZE bytes (used as BLAKE2b key)
  static bool deriveKey(Span<byte, ARCHIVE_KEY_SIZE> key, const String &password,
                        const ReadOnlySpan<byte, ARCHIVE_SALT_SIZE> salt) {
    return crypto_generichash(key.data(), ARCHIVE_KEY_SIZE, reinterpret_cast<const uint8_t *>(password.c_str()),
                              password.size(), salt.data(), ARCHIVE_SALT_SIZE) == 0;
  }

  // Derive a per-entry sub-key from masterKey + entryIndex using crypto_kdf.
  // entryKey  : output buffer of ARCHIVE_KEY_SIZE bytes
  // masterKey : input  buffer of ARCHIVE_KEY_SIZE bytes
  static void deriveEntryKey(Span<byte, ARCHIVE_KEY_SIZE> entryKey, const ReadOnlySpan<byte> masterKey,
                             const uint64_t entryIndex) {
    // crypto_kdf context must be exactly 8 bytes
    crypto_kdf_derive_from_key(entryKey.data(), ARCHIVE_KEY_SIZE, entryIndex, "DNHADATA", masterKey.data());
  }

  // Fill nonce with ARCHIVE_NONCE_SIZE random bytes.
  static void generateNonce(Span<byte, ARCHIVE_NONCE_SIZE> nonce) { randombytes_buf(nonce.data(), ARCHIVE_NONCE_SIZE); }

  // Fill salt with ARCHIVE_SALT_SIZE random bytes.
  static void generateSalt(byte salt[]) { randombytes_buf(salt, ARCHIVE_SALT_SIZE); }

  // Encrypt srcLen bytes of src into dst using ChaCha20-Poly1305.
  // dst must be at least srcLen + ARCHIVE_MAC_SIZE bytes.
  static bool encrypt(byte *dst, const ReadOnlySpan<byte> src, const byte nonce[], const byte key[]) {
    return crypto_secretbox_easy(dst, src.data(), src.size(), nonce, key) == 0;
  }

  // Decrypt srcLen bytes of src into dst using ChaCha20-Poly1305.
  // dst must be at least srcLen - ARCHIVE_MAC_SIZE bytes.
  // Returns false if authentication tag verification fails.
  static bool decrypt(byte *dst, const ReadOnlySpan<byte> src, const byte nonce[], const byte key[]) {
    return crypto_secretbox_open_easy(dst, src.data(), src.size(), nonce, key) == 0;
  }
};
} // namespace danmakufu