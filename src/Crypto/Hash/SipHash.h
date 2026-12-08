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
				namespace Detail
				{
					class Core
					{
					private:
						static constexpr uint64_t LengthMask = 0xffULL;
						static constexpr uint64_t FinalizationMarker = 0xffULL;
						static constexpr uint64_t WideMarker = 0xeeULL;
						static constexpr uint64_t SecondWordMarker = 0xddULL;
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
						static constexpr size_t KeySize = 16;

						Core(const uint8_t* key, const bool wide)
						{
							Reset(key, wide);
						}

						void Reset(const uint8_t* key, const bool wide)
						{
							const uint64_t key0 = LoadLittleEndian(key);
							const uint64_t key1 = LoadLittleEndian(key + WordBytes);
							V0 = InitialV0 ^ key0;
							V1 = InitialV1 ^ key1;
							V2 = InitialV2 ^ key0;
							V3 = InitialV3 ^ key1;
							if (wide)
								V1 ^= WideMarker;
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

						uint64_t FinishFirstWord(const bool wide)
						{
							const uint64_t finalBlock = Tail | ((TotalLength & LengthMask) << LengthShift);
							Compress(finalBlock);
							V2 ^= wide ? WideMarker : FinalizationMarker;
							return FinishWord();
						}

						uint64_t FinishSecondWord()
						{
							V1 ^= SecondWordMarker;
							return FinishWord();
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

						uint64_t FinishWord()
						{
							Round();
							Round();
							Round();
							Round();
							return V0 ^ V1 ^ V2 ^ V3;
						}
					};
				}

				class Hasher2_4_64
				{
				private:
					Detail::Core State;

				public:
					using SavedState = Hasher2_4_64;
					static constexpr size_t KeySize = Detail::Core::KeySize;
					static constexpr size_t DigestSize = 8;

					explicit Hasher2_4_64(const uint8_t* key) : State(key, false) {}

					SavedState GetState() const { return *this; }
					void SetState(const SavedState& state) { *this = state; }
					void Reset(const uint8_t* key) { State.Reset(key, false); }
					void Update(const void* data, const size_t length) { State.Update(data, length); }

					uint64_t Digest() const
					{
						Detail::Core snapshot = State;
						return snapshot.FinishFirstWord(false);
					}

					template <typename Result> Result DigestTruncated() const
					{
						return MicroPrimitive::Hash::Detail::TruncateDigest<Result>(Digest());
					}

					static uint64_t Hash(const uint8_t* key, const void* data, const size_t length)
					{
						Hasher2_4_64 hasher(key);
						hasher.Update(data, length);
						return hasher.Digest();
					}

					template <typename Result> static Result HashTruncated(const uint8_t* key, const void* data, const size_t length)
					{
						Hasher2_4_64 hasher(key);
						hasher.Update(data, length);
						return hasher.template DigestTruncated<Result>();
					}
				};

				class Hasher2_4_128
				{
				private:
					static constexpr uint8_t WordBytes = sizeof(uint64_t);
					static constexpr uint8_t BitsPerByte = 8;
					Detail::Core State;

				public:
					using SavedState = Hasher2_4_128;
					static constexpr size_t KeySize = Detail::Core::KeySize;
					static constexpr size_t DigestSize = 16;

					explicit Hasher2_4_128(const uint8_t* key) : State(key, true) {}

					SavedState GetState() const { return *this; }
					void SetState(const SavedState& state) { *this = state; }

					void Reset(const uint8_t* key) { State.Reset(key, true); }

					void Update(const void* data, const size_t length) { State.Update(data, length); }

					void Digest(uint8_t* output) const
					{
						Detail::Core snapshot = State;
						WriteWords(snapshot, output, DigestSize);
					}

					bool DigestTruncated(uint8_t* output, const size_t length) const
					{
						if (length > DigestSize || (output == nullptr && length != 0)) return false;
						if (length != 0)
						{
							Detail::Core snapshot = State;
							WriteWords(snapshot, output, length);
						}
						return true;
					}

					template <typename Result> Result DigestTruncated() const
					{
						Detail::Core snapshot = State;
						return MicroPrimitive::Hash::Detail::TruncateDigest<Result>(snapshot.FinishFirstWord(true));
					}

					static void Hash(const uint8_t* key, const void* data, const size_t length, uint8_t* output)
					{
						Hasher2_4_128 hasher(key);
						hasher.Update(data, length);
						hasher.Digest(output);
					}

					static bool HashTruncated(const uint8_t* key, const void* data, const size_t length, uint8_t* output, const size_t outputLength)
					{
						Hasher2_4_128 hasher(key);
						hasher.Update(data, length);
						return hasher.DigestTruncated(output, outputLength);
					}

					template <typename Result> static Result HashTruncated(const uint8_t* key, const void* data, const size_t length)
					{
						Hasher2_4_128 hasher(key);
						hasher.Update(data, length);
						return hasher.template DigestTruncated<Result>();
					}

				private:
					static void WriteWords(Detail::Core& snapshot, uint8_t* output, const size_t length)
					{
						uint64_t word = snapshot.FinishFirstWord(true);
						for (size_t i = 0; i < length; ++i)
						{
							if (i == WordBytes)
								word = snapshot.FinishSecondWord();
							output[i] = static_cast<uint8_t>(word);
							word >>= BitsPerByte;
						}
					}
				};
			}
		}
	}
}

#endif
