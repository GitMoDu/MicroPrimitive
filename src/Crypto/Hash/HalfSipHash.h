#ifndef _MICRO_PRIMITIVE_CRYPTO_HASH_HALF_SIP_HASH_h
#define _MICRO_PRIMITIVE_CRYPTO_HASH_HALF_SIP_HASH_h

#include "../../Hash/DigestTruncation.h"
#include <stddef.h>
#include <stdint.h>

namespace MicroPrimitive
{
	namespace Crypto
	{
		namespace Hash
		{
			namespace HalfSipHash
			{
				namespace Detail
				{
					template <typename Result> class HasherCore
					{
					private:
						static_assert(sizeof(Result) == sizeof(uint32_t) || sizeof(Result) == sizeof(uint64_t),
							"HalfSipHash result must be uint32_t or uint64_t");
						static constexpr uint32_t InitialV2 = 0x6c796765U;
						static constexpr uint32_t InitialV3 = 0x74656462U;
						static constexpr uint32_t WideInitialMarker = 0xeeU;
						static constexpr uint32_t NarrowFinalizationMarker = 0xffU;
						static constexpr uint32_t WideFinalizationMarker = 0xeeU;
						static constexpr uint32_t WideSecondFinalizationMarker = 0xddU;
						static constexpr uint8_t WordBytes = sizeof(uint32_t);
						static constexpr uint8_t BitsPerByte = 8;
						static constexpr uint8_t WordBits = WordBytes * BitsPerByte;
						static constexpr uint8_t LengthShift = WordBits - BitsPerByte;
						static constexpr uint8_t CompressionRounds = 2;
						static constexpr uint8_t FinalizationRounds = 4;
						static constexpr uint8_t RotateV1First = 5;
						static constexpr uint8_t RotateV0 = 16;
						static constexpr uint8_t RotateV3First = 8;
						static constexpr uint8_t RotateV3Second = 7;
						static constexpr uint8_t RotateV1Second = 13;
						static constexpr uint8_t RotateV2 = 16;

						uint32_t V0{};
						uint32_t V1{};
						uint32_t V2{};
						uint32_t V3{};
						uint8_t TotalLength{};
						uint32_t Tail{};
						uint8_t TailLength{};

					public:
						using SavedState = HasherCore;
						static constexpr size_t KeySize = 8;
						static constexpr size_t DigestSize = sizeof(Result);

						explicit HasherCore(const uint8_t* key)
						{
							Reset(key);
						}

						SavedState GetState() const
						{
							return *this;
						}

						void SetState(const SavedState& state)
						{
							*this = state;
						}

						// Key must point to KeySize readable bytes. Key words are read little-endian.
						void Reset(const uint8_t* key)
						{
							const uint32_t key0 = LoadLittleEndian(key);
							const uint32_t key1 = LoadLittleEndian(key + WordBytes);
							V0 = key0;
							V1 = key1;
							V2 = InitialV2 ^ key0;
							V3 = InitialV3 ^ key1;
							if (sizeof(Result) == sizeof(uint64_t))
								V1 ^= WideInitialMarker;
							TotalLength = 0;
							Tail = 0;
							TailLength = 0;
						}

						// Zero length is a no-op; otherwise data must point to length readable bytes.
						void Update(const void* data, const size_t length)
						{
							if (length == 0)
								return;

							const auto* bytes = static_cast<const uint8_t*>(data);
							size_t remaining = length;
							TotalLength = static_cast<uint8_t>(TotalLength + length);

							if (TailLength != 0)
							{
								while (TailLength < WordBytes && remaining != 0)
								{
									Tail |= static_cast<uint32_t>(*bytes) << (TailLength * BitsPerByte);
									++TailLength;
									++bytes;
									--remaining;
								}
								if (TailLength == WordBytes)
								{
									Compress(Tail);
									Tail = 0;
									TailLength = 0;
								}
							}

							while (remaining >= WordBytes)
							{
								Compress(LoadLittleEndian(bytes));
								bytes += WordBytes;
								remaining -= WordBytes;
							}

							while (remaining != 0)
							{
								Tail |= static_cast<uint32_t>(*bytes) << (TailLength * BitsPerByte);
								++TailLength;
								++bytes;
								--remaining;
							}
						}

						// Returns the numeric digest (little-endian output bytes) without changing state.
						Result Digest() const
						{
							HasherCore snapshot = *this;
							return snapshot.Finalize();
						}

						template <typename Truncated>
						Truncated DigestTruncated() const
						{
							MicroPrimitive::Hash::Detail::TruncateDigest<Truncated>(Result{});
							if (sizeof(Truncated) <= sizeof(uint32_t))
							{
								HasherCore snapshot = *this;
								return static_cast<Truncated>(snapshot.FinalizeFirstWord());
							}
							return static_cast<Truncated>(Digest());
						}

						static Result Hash(const uint8_t* key, const void* data, const size_t length)
						{
							HasherCore hasher(key);
							hasher.Update(data, length);
							return hasher.Digest();
						}

						template <typename Truncated>
						static Truncated HashTruncated(const uint8_t* key, const void* data, const size_t length)
						{
							HasherCore hasher(key);
							hasher.Update(data, length);
							return hasher.template DigestTruncated<Truncated>();
						}

					private:
						static uint32_t RotateLeft(const uint32_t value, const uint8_t amount)
						{
							return (value << amount) | (value >> (WordBits - amount));
						}

						static uint32_t LoadLittleEndian(const uint8_t* bytes)
						{
							uint32_t value = 0;
							for (uint8_t i = 0; i < WordBytes; ++i)
								value |= static_cast<uint32_t>(bytes[i]) << (i * BitsPerByte);
							return value;
						}

						void Round()
						{
							V0 += V1;
							V1 = RotateLeft(V1, RotateV1First);
							V1 ^= V0;
							V0 = RotateLeft(V0, RotateV0);
							V2 += V3;
							V3 = RotateLeft(V3, RotateV3First);
							V3 ^= V2;
							V0 += V3;
							V3 = RotateLeft(V3, RotateV3Second);
							V3 ^= V0;
							V2 += V1;
							V1 = RotateLeft(V1, RotateV1Second);
							V1 ^= V2;
							V2 = RotateLeft(V2, RotateV2);
						}

						void Compress(const uint32_t block)
						{
							V3 ^= block;
							for (uint8_t i = 0; i < CompressionRounds; ++i)
								Round();
							V0 ^= block;
						}

						uint32_t FinalizeFirstWord()
						{
							const uint32_t finalBlock = Tail | (static_cast<uint32_t>(TotalLength) << LengthShift);
							Compress(finalBlock);
							V2 ^= sizeof(Result) == sizeof(uint64_t) ? WideFinalizationMarker : NarrowFinalizationMarker;
							for (uint8_t i = 0; i < FinalizationRounds; ++i)
								Round();
							return V1 ^ V3;
						}

						Result Finalize()
						{
							const uint32_t firstWord = FinalizeFirstWord();
							if (sizeof(Result) == sizeof(uint32_t))
								return static_cast<Result>(firstWord);

							V1 ^= WideSecondFinalizationMarker;
							for (uint8_t i = 0; i < FinalizationRounds; ++i)
								Round();
							const uint32_t secondWord = V1 ^ V3;
							return static_cast<Result>(static_cast<uint64_t>(firstWord) | (static_cast<uint64_t>(secondWord) << WordBits));
						}
					};
				}

				using Hasher2_4_32 = Detail::HasherCore<uint32_t>;
				using Hasher2_4_64 = Detail::HasherCore<uint64_t>;
			}
		}
	}
}

#endif
