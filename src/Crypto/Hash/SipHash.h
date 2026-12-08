#ifndef _MICRO_PRIMITIVE_CRYPTO_HASH_SIP_HASH_h
#define _MICRO_PRIMITIVE_CRYPTO_HASH_SIP_HASH_h

#include <stddef.h>
#include <stdint.h>
#include "../../Hash/DigestTruncation.h"

namespace MicroPrimitive
{
	namespace Crypto
	{
		namespace Hash
		{
			// SipHash-2-4: a keyed pseudorandom function for short messages.
			namespace SipHash
			{
				class Hasher
				{
				private:
					static constexpr uint64_t LengthMask = 0xffULL;
					static constexpr uint64_t FinalizationMarker = 0xffULL;
					static constexpr uint64_t InitialV0 = 0x736f6d6570736575ULL;
					static constexpr uint64_t InitialV1 = 0x646f72616e646f6dULL;
					static constexpr uint64_t InitialV2 = 0x6c7967656e657261ULL;
					static constexpr uint64_t InitialV3 = 0x7465646279746573ULL;
					static constexpr uint8_t WordBytes = sizeof(uint64_t);
					static constexpr uint8_t BitsPerByte = 8;
					static constexpr uint8_t WordBits = WordBytes * BitsPerByte;
					static constexpr uint8_t LengthShift = WordBits - BitsPerByte;
					static constexpr uint8_t RotateV1First = 13;
					static constexpr uint8_t RotateV0 = 32;
					static constexpr uint8_t RotateV3First = 16;
					static constexpr uint8_t RotateV3Second = 21;
					static constexpr uint8_t RotateV1Second = 17;
					static constexpr uint8_t RotateV2 = 32;

					uint64_t V0{};
					uint64_t V1{};
					uint64_t V2{};
					uint64_t V3{};
					uint64_t TotalLength{};
					uint64_t Tail{};
					uint8_t TailLength{};

				public:
					using SavedState = Hasher;
					static constexpr size_t KeySize = 16;
					static constexpr size_t DigestSize = 8;

					explicit Hasher(const uint8_t* key)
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
						const uint64_t key0 = LoadLittleEndian(key);
						const uint64_t key1 = LoadLittleEndian(key + WordBytes);
						V0 = InitialV0 ^ key0;
						V1 = InitialV1 ^ key1;
						V2 = InitialV2 ^ key0;
						V3 = InitialV3 ^ key1;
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
						TotalLength += static_cast<uint64_t>(length);

						if (TailLength != 0)
						{
							while (TailLength < WordBytes && remaining != 0)
							{
								Tail |= static_cast<uint64_t>(*bytes) << (TailLength * BitsPerByte);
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
							Tail |= static_cast<uint64_t>(*bytes) << (TailLength * BitsPerByte);
							++TailLength;
							++bytes;
							--remaining;
						}
					}

					// Returns the 64-bit result without changing this hasher's state.
					uint64_t Digest() const
					{
						Hasher snapshot = *this;
						return snapshot.Finalize();
					}

					template <typename Result> Result DigestTruncated() const
					{
						return MicroPrimitive::Hash::Detail::TruncateDigest<Result>(Digest());
					}

					static uint64_t Hash(const uint8_t* key, const void* data, const size_t length)
					{
						Hasher hasher(key);
						hasher.Update(data, length);
						return hasher.Digest();
					}

					template <typename Result> static Result HashTruncated(const uint8_t* key, const void* data, const size_t length)
					{
						Hasher hasher(key);
						hasher.Update(data, length);
						return hasher.template DigestTruncated<Result>();
					}

				private:
					static uint64_t RotateLeft(const uint64_t value, const uint8_t amount)
					{
						return (value << amount) | (value >> (WordBits - amount));
					}

					static uint64_t LoadLittleEndian(const uint8_t* bytes)
					{
						uint64_t value = 0;
						for (uint8_t i = 0; i < WordBytes; ++i)
							value |= static_cast<uint64_t>(bytes[i]) << (i * BitsPerByte);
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

					void Compress(const uint64_t block)
					{
						V3 ^= block;
						Round();
						Round();
						V0 ^= block;
					}

					uint64_t Finalize()
					{
						const uint64_t finalBlock = Tail | ((TotalLength & LengthMask) << LengthShift);
						Compress(finalBlock);
						V2 ^= FinalizationMarker;
						Round();
						Round();
						Round();
						Round();
						return V0 ^ V1 ^ V2 ^ V3;
					}
				};
			}
		}
	}
}

#endif
