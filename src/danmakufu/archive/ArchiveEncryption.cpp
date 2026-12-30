#include "danmakufu/archive/ArchiveEncryption.hpp"

#include <sodium.h>

using namespace danmakufu;

bool ArchiveEncryption::init() {
  static_assert(ARCHIVE_SALT_SIZE == crypto_pwhash_SALTBYTES, "ARCHIVE_SALT_SIZE must match crypto_pwhash salt size");
  static_assert(
    ARCHIVE_NONCE_SIZE == crypto_aead_xchacha20poly1305_ietf_NPUBBYTES,
    "ARCHIVE_NONCE_SIZE must match XChaCha20-Poly1305 nonce size"
  );
  static_assert(
    ARCHIVE_KEY_SIZE == crypto_aead_xchacha20poly1305_ietf_KEYBYTES,
    "ARCHIVE_KEY_SIZE must be XChaCha20-Poly1305 key size"
  );
  static_assert(ARCHIVE_KEY_SIZE == crypto_kdf_KEYBYTES, "ARCHIVE_KEY_SIZE must be crypto_kdf key size");
  static_assert(
    ARCHIVE_MAC_SIZE == crypto_aead_xchacha20poly1305_ietf_ABYTES,
    "ARCHIVE_MAC_SIZE must match XChaCha20-Poly1305 MAC size"
  );

  return sodium_init() >= 0;
}

bool ArchiveEncryption::deriveKey(
  Span<byte, ARCHIVE_KEY_SIZE> key, const String &password, const ReadOnlySpan<byte, ARCHIVE_SALT_SIZE> salt
) {
  return crypto_pwhash(
           key.data(),
           key.size(),
           password.c_str(),
           password.size(),
           salt.data(),
           crypto_pwhash_OPSLIMIT_MIN,
           crypto_pwhash_MEMLIMIT_MIN,
           crypto_pwhash_ALG_ARGON2ID13
         ) == 0;
}

void ArchiveEncryption::deriveEntryKey(
  Span<byte, ARCHIVE_KEY_SIZE> entryKey, const ReadOnlySpan<byte> masterKey, const uint64_t entryIndex
) {
  // crypto_kdf context must be exactly 8 bytes
  crypto_kdf_derive_from_key(entryKey.data(), entryKey.size(), entryIndex, "DNHADATA", masterKey.data());
}

void ArchiveEncryption::generateNonce(Span<byte, ARCHIVE_NONCE_SIZE> nonce) {
  randombytes_buf(nonce.data(), nonce.size());
}

void ArchiveEncryption::generateSalt(Span<byte, ARCHIVE_SALT_SIZE> salt) { randombytes_buf(salt.data(), salt.size()); }

bool ArchiveEncryption::encrypt(
  Span<byte> dst, const ReadOnlySpan<byte> src, const ReadOnlySpan<byte> nonce, const ReadOnlySpan<byte> key
) {
  return crypto_aead_xchacha20poly1305_ietf_encrypt(
           dst.data(), nullptr, src.data(), src.size(), nullptr, 0, nullptr, nonce.data(), key.data()
         ) == 0;
}

bool ArchiveEncryption::decrypt(
  Span<byte> dst, const ReadOnlySpan<byte> src, const ReadOnlySpan<byte> nonce, const ReadOnlySpan<byte> key
) {
  return crypto_aead_xchacha20poly1305_ietf_decrypt(
           dst.data(), nullptr, nullptr, src.data(), src.size(), nullptr, 0, nonce.data(), key.data()
         ) == 0;
}