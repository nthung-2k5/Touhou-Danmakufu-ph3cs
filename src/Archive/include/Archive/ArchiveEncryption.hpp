#pragma once
#include <sodium.h>

namespace danmakufu {
constexpr size_t ARCHIVE_SALT_SIZE = 16;  // == crypto_pwhash_SALTBYTES used as Argon2id key
constexpr size_t ARCHIVE_NONCE_SIZE = 24; // == crypto_aead_xchacha20poly1305_ietf_NPUBBYTES
constexpr size_t ARCHIVE_KEY_SIZE = 32;   // == crypto_aead_xchacha20poly1305_ietf_KEYBYTES / crypto_kdf_KEYBYTES
constexpr size_t ARCHIVE_MAC_SIZE = 16;   // == crypto_aead_xchacha20poly1305_ietf_ABYTES

namespace ArchiveEncryption {
constexpr Str HEADER_ARCHIVEFILE{"DNHA3\0\0\0", 8}; // "DNHA3" + 3 null bytes for padding
constexpr auto ARCHIVE_ENCRYPTION_KEY = "Mima for Touhou 18";

// Call once at engine startup; wraps sodium_init().
bool init();

// Derive master key from password + salt using Argon2id.
// key   : output buffer of ARCHIVE_KEY_SIZE bytes
// salt  : input  buffer of ARCHIVE_SALT_SIZE bytes (used as Argon2id key)
bool deriveKey(Span<byte, ARCHIVE_KEY_SIZE> key, const String &password, ReadOnlySpan<byte, ARCHIVE_SALT_SIZE> salt);

// Derive a per-entry sub-key from masterKey + entryIndex using crypto_kdf.
// entryKey  : output buffer of ARCHIVE_KEY_SIZE bytes
// masterKey : input  buffer of ARCHIVE_KEY_SIZE bytes
void deriveEntryKey(Span<byte, ARCHIVE_KEY_SIZE> entryKey, ReadOnlySpan<byte> masterKey, uint64_t entryIndex);

// Fill nonce with ARCHIVE_NONCE_SIZE random bytes.
void generateNonce(Span<byte, ARCHIVE_NONCE_SIZE> nonce);

// Fill salt with ARCHIVE_SALT_SIZE random bytes.
void generateSalt(Span<byte, ARCHIVE_SALT_SIZE> salt);

// Encrypt srcLen bytes of src into dst using XChaCha20-Poly1305.
// dst must be at least srcLen + ARCHIVE_MAC_SIZE bytes.
bool encrypt(Span<byte> dst, ReadOnlySpan<byte> src, ReadOnlySpan<byte> nonce, ReadOnlySpan<byte> key);

// Decrypt srcLen bytes of src into dst using XChaCha20-Poly1305.
// dst must be at least srcLen - ARCHIVE_MAC_SIZE bytes.
// Returns false if authentication tag verification fails.
bool decrypt(Span<byte> dst, ReadOnlySpan<byte> src, ReadOnlySpan<byte> nonce, ReadOnlySpan<byte> key);
}; // namespace ArchiveEncryption
} // namespace danmakufu