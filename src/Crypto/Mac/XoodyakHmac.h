#ifndef _MICRO_PRIMITIVE_CRYPTO_MAC_XOODYAK_HMAC_h
#define _MICRO_PRIMITIVE_CRYPTO_MAC_XOODYAK_HMAC_h

#include <stddef.h>
#include <stdint.h>
#include "../../Vendor/lwc-finalists/Xoodyak/xoodyak-hmac.h"

extern "C" {
int aead_check_tag(unsigned char*, size_t, const unsigned char*, const unsigned char*, size_t);
void aead_clean(void*, unsigned);
}

namespace MicroPrimitive
{
	namespace Crypto
	{
		namespace Mac
		{
			namespace Xoodyak { namespace Hmac
			{
				enum class StatusEnum : uint8_t { Ok, InvalidArgument, NotInitialized, Mismatch };

				// The key is borrowed and must remain unchanged until Reset or destruction.
				class Calculator
				{
				private:
					xoodyak_hmac_state_t State{};
					const uint8_t* Key = nullptr;
					size_t KeyLength = 0;
					bool Initialized = false;

				public:
					static constexpr size_t DigestSize = XOODYAK_HMAC_SIZE;
					Calculator() = default;
					Calculator(const Calculator&) = delete;
					Calculator& operator=(const Calculator&) = delete;
					~Calculator() { Clear(); }

					void Clear()
					{
						aead_clean(&State, sizeof(State));
						Key = nullptr;
						KeyLength = 0;
						Initialized = false;
					}

					StatusEnum Reset(const void* key, const size_t length)
					{
						Clear();
						if (key == nullptr && length != 0) return StatusEnum::InvalidArgument;
						Key = static_cast<const uint8_t*>(key);
						KeyLength = length;
						xoodyak_hmac_init(&State, Key, KeyLength);
						Initialized = true;
						return StatusEnum::Ok;
					}

					StatusEnum Update(const void* data, const size_t length)
					{
						if (!Initialized) return StatusEnum::NotInitialized;
						if (data == nullptr && length != 0) return StatusEnum::InvalidArgument;
						if (length != 0) xoodyak_hmac_update(&State, static_cast<const uint8_t*>(data), length);
						return StatusEnum::Ok;
					}

					// Non-destructive digest; shorter tags are prefixes of the full digest.
					StatusEnum Digest(uint8_t* output, const size_t length) const
					{
						if (!Initialized) return StatusEnum::NotInitialized;
						if (output == nullptr || length == 0 || length > DigestSize) return StatusEnum::InvalidArgument;
						auto snapshot = State;
						uint8_t digest[DigestSize];
						xoodyak_hmac_finalize(&snapshot, Key, KeyLength, digest);
						for (size_t i = 0; i < length; ++i) output[i] = digest[i];
						aead_clean(digest, sizeof(digest));
						aead_clean(&snapshot, sizeof(snapshot));
						return StatusEnum::Ok;
					}

					// Compares all tag bytes without an early exit.
					StatusEnum Verify(const uint8_t* tag, const size_t length) const
					{
						if (!Initialized) return StatusEnum::NotInitialized;
						if (tag == nullptr || length == 0 || length > DigestSize) return StatusEnum::InvalidArgument;
						uint8_t digest[DigestSize];
						Digest(digest, length);
						const int result = aead_check_tag(nullptr, 0, digest, tag, length);
						aead_clean(digest, sizeof(digest));
						return result == 0 ? StatusEnum::Ok : StatusEnum::Mismatch;
					}
				};
			} }
		}
	}
}
#endif
