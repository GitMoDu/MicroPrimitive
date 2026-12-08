#ifndef _MICRO_PRIMITIVE_HASH_SEEDED_XOR_SHIFT_HASH_h
#define _MICRO_PRIMITIVE_HASH_SEEDED_XOR_SHIFT_HASH_h

#include <stdint.h>
#include "DigestTruncation.h"

namespace MicroPrimitive
{
	namespace Hash
	{
		// Seeded xorshift integer hash: deterministic and non-cryptographic.
		// Seed, input, mixer and output use the same 8-, 16-, 32- or 64-bit width.
		// Hashing does not advance state; changing the seed changes an XOR offset,
		// not the input collision pattern. The 8-, 16- and 64-bit variants are experimental.
		// Xorshift parameters: Marsaglia, "Xorshift RNGs" (32/64 bits); see README for 8/16.
		namespace SeededXorShiftHash
		{
			namespace Detail
			{
				template <typename State, State Prime, unsigned Left1, unsigned Right, unsigned Left2>
				class SeededXorShiftHash
				{
				private:
					State MixedSeed;

				public:
					explicit SeededXorShiftHash(const State seed = 0)
					{
						SetSeed(seed);
					}

					void SetSeed(const State seed)
					{
						const State product = static_cast<State>(Arithmetic{ Prime } * seed);
						MixedSeed = Mix(static_cast<State>(product ^ (Arithmetic{ seed } << 3) ^ (seed >> 7)));
					}

					State Hash(const State value) const
					{
						return Mix(static_cast<State>(MixedSeed ^ Prepare(value)));
					}

					template <typename Result> Result HashTruncated(const State value) const
					{
						return MicroPrimitive::Hash::Detail::TruncateDigest<Result>(Hash(value));
					}

				private:
					using Arithmetic = decltype(State{} + 0U);

					static State Prepare(const State value)
					{
						return static_cast<State>(value ^ (Arithmetic{ value } << 3) ^ (value >> 7));
					}

					static State Mix(const State value)
					{
						State mixed = value;
						mixed = static_cast<State>(mixed ^ (Arithmetic{ mixed } << Left1));
						mixed = static_cast<State>(mixed ^ (mixed >> Right));
						mixed = static_cast<State>(mixed ^ (Arithmetic{ mixed } << Left2));
						return mixed;
					}
				};
			}

			// 8-bit mixer: shifts (3, 5, 4), multiplier 0x93.
			using Hasher8 = Detail::SeededXorShiftHash<uint8_t, 0x93, 3, 5, 4>;

			// 16-bit mixer: shifts (4, 3, 7), multiplier 0x0193.
			using Hasher16 = Detail::SeededXorShiftHash<uint16_t, 0x0193, 4, 3, 7>;

			// 32-bit mixer: shifts (13, 17, 5), multiplier 0x01000193.
			using Hasher32 = Detail::SeededXorShiftHash<uint32_t, UINT32_C(16777619), 13, 17, 5>;

			// 64-bit mixer: shifts (13, 7, 17), 64-bit FNV prime multiplier.
			using Hasher64 = Detail::SeededXorShiftHash<uint64_t, UINT64_C(1099511628211), 13, 7, 17>;
		}
	}
}
#endif
