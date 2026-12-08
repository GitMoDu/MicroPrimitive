#ifndef _MICRO_PRIMITIVE_CRYPTO_HASH_XOODYAK_h
#define _MICRO_PRIMITIVE_CRYPTO_HASH_XOODYAK_h

#include <stddef.h>
#include <stdint.h>
#include "../../Vendor/lwc-finalists/Xoodyak/xoodyak-hash.h"

namespace MicroPrimitive
{
	namespace Crypto
	{
		namespace Hash
		{
			namespace Xoodyak
			{
				// Xoodyak hash and XOF; an unkeyed hash is not a MAC.
				class Hasher
				{
				private:
					xoodyak_hash_state_t State;

				public:
					using SavedState = Hasher;
					static constexpr size_t DigestSize = XOODYAK_HASH_SIZE;

					Hasher()
					{
						Reset();
					}

					SavedState GetState() const
					{
						return *this;
					}

					void SetState(const SavedState& state)
					{
						*this = state;
					}

					void Reset()
					{
						xoodyak_hash_init(&State);
					}

					// Zero length is a no-op; otherwise data must point to length readable bytes.
					// A nonempty update after squeezing begins a new absorb phase.
					void Update(const void* data, const size_t length)
					{
						if (length != 0)
						{
							xoodyak_hash_absorb(&State, static_cast<const uint8_t*>(data), length);
						}
					}

					// Integer updates absorb bytes in little-endian order.
					void Update(const uint8_t value)
					{
						Update(&value, sizeof(value));
					}

					void Update(const uint16_t value)
					{
						const uint8_t bytes[] = { static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8) };
						Update(bytes, sizeof(bytes));
					}

					void Update(const uint32_t value)
					{
						const uint8_t bytes[] = { static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
							static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24) };
						Update(bytes, sizeof(bytes));
					}

					// Writes DigestSize bytes without changing state; after Squeeze, previews the next bytes.
					void Digest(uint8_t* output) const
					{
						auto snapshot = State;
						xoodyak_hash_finalize(&snapshot, output);
					}

					// Advances the XOF stream; output must hold length bytes unless length is zero.
					void Squeeze(uint8_t* output, const size_t length)
					{
						if (length != 0) xoodyak_hash_squeeze(&State, output, length);
					}

					// Hashes one buffer into a DigestSize-byte output.
					static void Hash(const void* data, const size_t length, uint8_t* output)
					{
						Hasher hasher;
						hasher.Update(data, length);
						hasher.Digest(output);
					}
				};
			}
		}
	}
}

#endif