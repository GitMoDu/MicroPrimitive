#ifndef _MICRO_PRIMITIVE_HASH_JENKINS_h
#define _MICRO_PRIMITIVE_HASH_JENKINS_h

#include <stddef.h>
#include <stdint.h>
#include "DigestTruncation.h"

namespace MicroPrimitive
{
	namespace Hash
	{
		// Bob Jenkins' one-at-a-time (OAAT) non-cryptographic byte hash.
		// Supports streaming, reusable state and 8-, 16- and 32-bit digests.
		// The narrow native-width variants are experimental; folded variants retain wider state.
		namespace Jenkins
		{
			namespace Detail
			{
				template <typename State, unsigned MixLeft, unsigned MixRight, unsigned FinalLeft1, unsigned FinalRight,
					unsigned FinalLeft2>
				class JenkinsOaat
				{
				private:
					State CurrentState{};

				public:
					using SavedState = JenkinsOaat;

					constexpr JenkinsOaat() = default;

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
						CurrentState = State{};
					}

					void Update(const void* data, const size_t length)
					{
						auto bytes = static_cast<const uint8_t*>(data);
						size_t remaining = length;
						while (remaining != 0)
						{
							MixByte(*bytes);
							++bytes;
							--remaining;
						}
					}

					State Digest() const
					{
						auto value = AddShifted<FinalLeft1>(CurrentState);
						value = XorShifted<FinalRight>(value);
						return AddShifted<FinalLeft2>(value);
					}

					template <typename Result> Result DigestTruncated() const
					{
						return MicroPrimitive::Hash::Detail::TruncateDigest<Result>(Digest());
					}

					static State Hash(const void* data, const size_t length)
					{
						JenkinsOaat hasher;
						hasher.Update(data, length);
						return hasher.Digest();
					}

					template <typename Result> static Result HashTruncated(const void* data, const size_t length)
					{
						JenkinsOaat hasher;
						hasher.Update(data, length);
						return hasher.template DigestTruncated<Result>();
					}

				private:
					// Unsigned promotion avoids signed shift overflow without widening AVR to 32 bits.
					using Arithmetic = decltype(State{} + 0U);

					template <unsigned Shift> static constexpr State AddShifted(const State value)
					{
						return static_cast<State>(Arithmetic{ value } + (Arithmetic{ value } << Shift));
					}

					template <unsigned Shift> static constexpr State XorShifted(const State value)
					{
						return static_cast<State>(value ^ (value >> Shift));
					}

					void MixByte(const uint8_t byte)
					{
						CurrentState = static_cast<State>(Arithmetic{ CurrentState } + byte);
						CurrentState = AddShifted<MixLeft>(CurrentState);
						CurrentState = XorShifted<MixRight>(CurrentState);
					}
				};
			}

			// Custom 8-bit mixing constants and state.
			using Hasher8 = Detail::JenkinsOaat<uint8_t, 3, 1, 2, 4, 3>;

			// Custom 16-bit mixing constants and state.
			using Hasher16 = Detail::JenkinsOaat<uint16_t, 5, 3, 3, 6, 6>;

			// Original 32-bit OAAT mixing constants.
			using Hasher32 = Detail::JenkinsOaat<uint32_t, 10, 6, 3, 11, 15>;

			namespace Detail
			{
				template <typename Hasher, typename Result, unsigned Shift> class FoldedJenkins
				{
				private:
					Hasher InnerHasher{};

				public:
					using SavedState = FoldedJenkins;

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
						InnerHasher.Reset();
					}
					void Update(const void* data, const size_t length)
					{
						InnerHasher.Update(data, length);
					}

					Result Digest() const
					{
						return Fold(InnerHasher.Digest());
					}

					template <typename Truncated> Truncated DigestTruncated() const
					{
						return MicroPrimitive::Hash::Detail::TruncateDigest<Truncated>(Digest());
					}

					static Result Hash(const void* data, const size_t length)
					{
						FoldedJenkins hasher;
						hasher.Update(data, length);
						return hasher.Digest();
					}

					template <typename Truncated> static Truncated HashTruncated(const void* data, const size_t length)
					{
						FoldedJenkins hasher;
						hasher.Update(data, length);
						return hasher.template DigestTruncated<Truncated>();
					}

				private:
					using DigestType = decltype(Hasher{}.Digest());

					static constexpr Result Fold(const DigestType value)
					{
						return static_cast<Result>(value ^ (value >> Shift));
					}
				};
			}

			// XOR-fold the finalized 32-bit digest to 16 bits.
			using Hasher16Fold32 = Detail::FoldedJenkins<Hasher32, uint16_t, 16>;

			// XOR-fold the finalized 16-bit digest to 8 bits.
			using Hasher8Fold16 = Detail::FoldedJenkins<Hasher16, uint8_t, 8>;

			// XOR-fold all four bytes of the finalized 32-bit digest.
			using Hasher8Fold32 = Detail::FoldedJenkins<Hasher16Fold32, uint8_t, 8>;
		}
	}
}
#endif