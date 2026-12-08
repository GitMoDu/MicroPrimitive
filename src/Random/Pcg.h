#ifndef _MICRO_PRIMITIVE_RANDOM_PCG_h
#define _MICRO_PRIMITIVE_RANDOM_PCG_h

#include <stdint.h>

namespace MicroPrimitive
{
	namespace Random
	{
		// Permuted Congruential Generator (PCG): a family of pseudorandom generators
		// combining a congruential state transition with a permuted output function.
		// Deterministic and non-cryptographic; not suitable for security secrets.
		namespace Pcg
		{
			struct SavedState
			{
				uint64_t State;
				uint64_t Increment;
			};

			// PCG XSH-RR 64/32: 64-bit state, 32-bit output, explicit seed and stream,
			// and save/restore support. Adapted from minimal PCG32, copyright 2014 M.E. O'Neill.
			// Apache-2.0; see PCG-LICENSE.txt. Modified API and seeding/state handling.
			class Generator32
			{
			private:
				static constexpr uint64_t Multiplier = 6364136223846793005ULL;
				static constexpr unsigned XorShift = 18;
				static constexpr unsigned OutputShift = 27;
				static constexpr unsigned RotationShift = 59;
				static constexpr unsigned RotationMask = 31;

			private:
				SavedState CurrentState;

			public:
				Generator32(const uint64_t seed, const uint64_t stream)
				{
					Seed(seed, stream);
				}

				void Seed(const uint64_t seed, const uint64_t stream)
				{
					CurrentState.State = 0;
					CurrentState.Increment = (stream << 1) | 1;
					Next();
					CurrentState.State += seed;
					Next();
				}

				uint32_t Next()
				{
					const uint64_t old = CurrentState.State;
					CurrentState.State = (old * Multiplier) + CurrentState.Increment;
					const uint32_t xorshifted = static_cast<uint32_t>(((old >> XorShift) ^ old) >> OutputShift);
					const uint32_t rotation = static_cast<uint32_t>(old >> RotationShift);
					return (xorshifted >> rotation) | (xorshifted << ((0U - rotation) & RotationMask));
				}

				SavedState GetState() const
				{
					return CurrentState;
				}

				void SetState(const SavedState& state)
				{
					CurrentState = state;
					CurrentState.Increment |= 1;
				}
			};
		}
	}
}

#endif
