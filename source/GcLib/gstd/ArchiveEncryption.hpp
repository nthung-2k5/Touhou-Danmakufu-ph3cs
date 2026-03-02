#pragma once
#include "../pch.h"

namespace gstd {
	// Fixed-size constants that mirror libsodium values.
	// Defined here so headers that include this file do not require sodium.h.
	constexpr size_t ARCHIVE_SALT_SIZE  = 16;   // == crypto_secretbox_KEYBYTES used as BLAKE2b key
	constexpr size_t ARCHIVE_NONCE_SIZE = 24;   // == crypto_secretbox_NONCEBYTES
	constexpr size_t ARCHIVE_KEY_SIZE   = 32;   // == crypto_secretbox_KEYBYTES / crypto_kdf_KEYBYTES
	constexpr size_t ARCHIVE_MAC_SIZE   = 16;   // == crypto_secretbox_MACBYTES

	class ArchiveEncryption {
	public:
		static constexpr const char* HEADER_ARCHIVEFILE = "DNHA3\0\0\0";
		static const std::string ARCHIVE_ENCRYPTION_KEY;

		// Call once at engine startup; wraps sodium_init().
		// TODO: call ArchiveEncryption::Init() in Application::Initialize() (or DxWindow startup)
		static bool Init() {
#if defined(DNH_PROJ_EXECUTOR) || defined(DNH_PROJ_FILEARCHIVER)
			return sodium_init() >= 0;
#else
			return true;
#endif
		}

		// Derive master key from password + salt using BLAKE2b.
		// key   : output buffer of ARCHIVE_KEY_SIZE bytes
		// salt  : input  buffer of ARCHIVE_SALT_SIZE bytes (used as BLAKE2b key)
		static bool DeriveKey(uint8_t key[], const std::string& password, const uint8_t salt[]) {
#if defined(DNH_PROJ_EXECUTOR) || defined(DNH_PROJ_FILEARCHIVER)
			return crypto_generichash(
				key,   ARCHIVE_KEY_SIZE,
				reinterpret_cast<const uint8_t*>(password.c_str()), password.size(),
				salt,  ARCHIVE_SALT_SIZE) == 0;
#else
			return false;
#endif
		}

		// Derive a per-entry sub-key from masterKey + entryIndex using crypto_kdf.
		// entryKey  : output buffer of ARCHIVE_KEY_SIZE bytes
		// masterKey : input  buffer of ARCHIVE_KEY_SIZE bytes
		static void DeriveEntryKey(uint8_t entryKey[], const uint8_t masterKey[], uint64_t entryIndex) {
#if defined(DNH_PROJ_EXECUTOR) || defined(DNH_PROJ_FILEARCHIVER)
			// crypto_kdf context must be exactly 8 bytes
			crypto_kdf_derive_from_key(entryKey, ARCHIVE_KEY_SIZE, entryIndex, "DNHADATA", masterKey);
#endif
		}

		// Fill nonce with ARCHIVE_NONCE_SIZE random bytes.
		static void GenerateNonce(uint8_t nonce[]) {
#if defined(DNH_PROJ_EXECUTOR) || defined(DNH_PROJ_FILEARCHIVER)
			randombytes_buf(nonce, ARCHIVE_NONCE_SIZE);
#endif
		}

		// Fill salt with ARCHIVE_SALT_SIZE random bytes.
		static void GenerateSalt(uint8_t salt[]) {
#if defined(DNH_PROJ_EXECUTOR) || defined(DNH_PROJ_FILEARCHIVER)
			randombytes_buf(salt, ARCHIVE_SALT_SIZE);
#endif
		}

		// Encrypt srcLen bytes of src into dst using ChaCha20-Poly1305.
		// dst must be at least srcLen + ARCHIVE_MAC_SIZE bytes.
		static bool Encrypt(uint8_t* dst, const uint8_t* src, size_t srcLen,
		                    const uint8_t nonce[], const uint8_t key[]) {
#if defined(DNH_PROJ_EXECUTOR) || defined(DNH_PROJ_FILEARCHIVER)
			return crypto_secretbox_easy(dst, src, srcLen, nonce, key) == 0;
#else
			return false;
#endif
		}

		// Decrypt srcLen bytes of src into dst using ChaCha20-Poly1305.
		// dst must be at least srcLen - ARCHIVE_MAC_SIZE bytes.
		// Returns false if authentication tag verification fails.
		static bool Decrypt(uint8_t* dst, const uint8_t* src, size_t srcLen,
		                    const uint8_t nonce[], const uint8_t key[]) {
#if defined(DNH_PROJ_EXECUTOR) || defined(DNH_PROJ_FILEARCHIVER)
			return crypto_secretbox_open_easy(dst, src, srcLen, nonce, key) == 0;
#else
			return false;
#endif
		}
	};
	inline const std::string ArchiveEncryption::ARCHIVE_ENCRYPTION_KEY = "Mima for Touhou 18";
}