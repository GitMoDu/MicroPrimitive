#ifndef _MICRO_PRIMITIVE_CRYPTO_RANDOM_XOODYAK_h
#define _MICRO_PRIMITIVE_CRYPTO_RANDOM_XOODYAK_h

#include <stddef.h>
#include <stdint.h>
#include "../../Vendor/lwc-finalists/Xoodyak/xoodyak-prng.h"

namespace MicroPrimitive
{
	namespace Crypto
	{
		namespace Random
		{
			namespace Xoodyak
			{
				enum class StatusEnum : uint8_t
				{
					Ok,
					OkWithoutSystemEntropy,
					InvalidArgument,
					NotInitialized,
					ReseedRequired,
					SystemEntropyFailure
				};

				// The caller supplies and protects unpredictable seed and reseed material.
				class Generator
				{
				private:
					xoodyak_prng_state_t State{};
					bool Initialized = false;

				public:
					static constexpr size_t ReseedInterval = 16384;
					Generator() = default;
					Generator(const Generator&) = delete;
					Generator& operator=(const Generator&) = delete;
					~Generator() { Clear(); }

					void Clear()
					{
						xoodyak_prng_free(&State);
						Initialized = false;
					}

					// Initializes with caller material even if the upstream system source fails.
					StatusEnum Seed(const void* seed, const size_t length)
					{
						if (seed == nullptr || length == 0) return StatusEnum::InvalidArgument;
						Clear();
						const int systemSeeded = xoodyak_prng_init(&State);
						xoodyak_prng_feed(&State, static_cast<const uint8_t*>(seed), length);
						Initialized = true;
						return systemSeeded ? StatusEnum::Ok : StatusEnum::OkWithoutSystemEntropy;
					}

					// Resets the upstream generation budget after mixing fresh caller material.
					StatusEnum Reseed(const void* seed, const size_t length)
					{
						if (!Initialized) return StatusEnum::NotInitialized;
						if (seed == nullptr || length == 0) return StatusEnum::InvalidArgument;
						xoodyak_prng_feed(&State, static_cast<const uint8_t*>(seed), length);
						// Upstream feed does not reset its public reseed counter.
						State.s.count = 0;
						return StatusEnum::Ok;
					}

					// The budget counts 16 bytes for each full or partial output block.
					StatusEnum Generate(void* output, const size_t length)
					{
						if (!Initialized) return StatusEnum::NotInitialized;
						if (output == nullptr && length != 0) return StatusEnum::InvalidArgument;
						if (length == 0) return StatusEnum::Ok;
						if (length > State.s.limit - State.s.count) return StatusEnum::ReseedRequired;
						if (!xoodyak_prng_fetch(&State, static_cast<uint8_t*>(output), length))
						{
							volatile uint8_t* bytes = static_cast<volatile uint8_t*>(output);
							for (size_t i = 0; i < length; ++i) bytes[i] = 0;
							Clear();
							return StatusEnum::SystemEntropyFailure;
						}
						return StatusEnum::Ok;
					}
				};
			}
		}
	}
}
#endif
