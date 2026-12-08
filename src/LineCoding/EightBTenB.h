#ifndef _MICRO_PRIMITIVE_LINE_CODING_EIGHT_B_TEN_B_h
#define _MICRO_PRIMITIVE_LINE_CODING_EIGHT_B_TEN_B_h

#include <stddef.h>
#include <stdint.h>

namespace MicroPrimitive
{
	namespace LineCoding
	{
		namespace EightBTenB
		{
			enum class Disparity : uint8_t { Negative, Positive };
			enum class StatusEnum : uint8_t { Ok, InvalidArgument, OutputTooSmall, InvalidEncoding, SizeOverflow };

			struct Result
			{
				StatusEnum Code;
				size_t Length;
				Disparity NextDisparity;
				constexpr bool IsSuccess() const { return Code == StatusEnum::Ok; }
			};

			struct SymbolResult
			{
				StatusEnum Code;
				uint16_t Value;
				Disparity NextDisparity;
				constexpr bool IsSuccess() const { return Code == StatusEnum::Ok; }
			};

			class Codec
			{
			public:
				static constexpr Result GetEncodedBufferSize(const size_t length)
				{
					return length > SIZE_MAX - (length / 4 + (length % 4 != 0)) ?
						Result{ StatusEnum::SizeOverflow, 0, Disparity::Negative } :
						Result{ StatusEnum::Ok, length + length / 4 + (length % 4 != 0), Disparity::Negative };
				}

				// The most significant symbol bit is the first transmitted bit (a).
				static SymbolResult EncodeSymbol(const uint8_t value, const Disparity initial)
				{
					if (!Valid(initial)) return { StatusEnum::InvalidArgument, 0, initial };
					Disparity next = initial;
					const uint8_t six = EncodeSix(value & 31, next);
					const uint8_t four = EncodeFour(value & 31, value >> 5, next);
					return { StatusEnum::Ok, static_cast<uint16_t>((static_cast<uint16_t>(six) << 4) | four), next };
				}

				static SymbolResult DecodeSymbol(const uint16_t symbol, const Disparity initial)
				{
					if (!Valid(initial)) return { StatusEnum::InvalidArgument, 0, initial };
					if (symbol > 0x3ff) return { StatusEnum::InvalidEncoding, 0, initial };
					const uint8_t six = static_cast<uint8_t>(symbol >> 4);
					for (uint8_t x = 0; x < 32; ++x)
					{
						Disparity middle = initial;
						if (EncodeSix(x, middle) != six) continue;
						for (uint8_t y = 0; y < 8; ++y)
						{
							Disparity next = middle;
							if (EncodeFour(x, y, next) == (symbol & 15))
								return { StatusEnum::Ok, static_cast<uint16_t>((y << 5) | x), next };
						}
						break;
					}
					return { StatusEnum::InvalidEncoding, 0, initial };
				}

				static Result Encode(const void* data, const size_t length, void* output, const size_t capacity, const Disparity initial)
				{
					if (!Valid(initial) || (data == nullptr && length != 0) || (output == nullptr && capacity != 0))
						return { StatusEnum::InvalidArgument, 0, initial };
					const auto required = GetEncodedBufferSize(length);
					if (!required.IsSuccess()) return { required.Code, 0, initial };
					if (capacity < required.Length) return { StatusEnum::OutputTooSmall, 0, initial };
					const auto input = static_cast<const uint8_t*>(data);
					auto encoded = static_cast<uint8_t*>(output);
					Disparity next = initial;
					uint16_t pending = 0;
					uint8_t bits = 0;
					for (size_t i = 0; i < length; ++i)
					{
						const auto symbol = EncodeSymbol(input[i], next);
						next = symbol.NextDisparity;
						pending = static_cast<uint16_t>((pending << 10) | symbol.Value);
						bits += 10;
						*encoded++ = static_cast<uint8_t>(pending >> (bits - 8));
						bits -= 8;
						if (bits == 8) { *encoded++ = static_cast<uint8_t>(pending); bits = 0; }
					}
					if (bits != 0) *encoded = static_cast<uint8_t>(pending << (8 - bits));
					return { StatusEnum::Ok, required.Length, next };
				}

				static Result Decode(const void* data, const size_t length, void* output, const size_t capacity, const Disparity initial)
				{
					if (!Valid(initial) || (data == nullptr && length != 0) || (output == nullptr && capacity != 0))
						return { StatusEnum::InvalidArgument, 0, initial };
					if (length % 5 == 1) return { StatusEnum::InvalidEncoding, 0, initial };
					const size_t decodedLength = (length / 5) * 4 + (length % 5 == 0 ? 0 : length % 5 - 1);
					if (capacity < decodedLength) return { StatusEnum::OutputTooSmall, 0, initial };
					const auto input = static_cast<const uint8_t*>(data);
					auto decoded = static_cast<uint8_t*>(output);
					Disparity next = initial;
					uint16_t pending = 0;
					uint8_t bits = 0;
					size_t read = 0;
					for (size_t i = 0; i < decodedLength; ++i)
					{
						while (bits < 10) { pending = static_cast<uint16_t>((pending << 8) | input[read++]); bits += 8; }
						bits -= 10;
						const auto symbol = DecodeSymbol(static_cast<uint16_t>((pending >> bits) & 0x3ff), next);
						if (!symbol.IsSuccess()) return { symbol.Code, 0, initial };
						decoded[i] = static_cast<uint8_t>(symbol.Value);
						next = symbol.NextDisparity;
					}
					if (bits != 0 && (pending & ((1U << bits) - 1)) != 0) return { StatusEnum::InvalidEncoding, 0, initial };
					return { StatusEnum::Ok, decodedLength, next };
				}

			private:
				static bool Valid(const Disparity value) { return value == Disparity::Negative || value == Disparity::Positive; }
				static void Flip(Disparity& value) { value = value == Disparity::Negative ? Disparity::Positive : Disparity::Negative; }

				static uint8_t EncodeSix(const uint8_t x, Disparity& disparity)
				{
					static const uint8_t negative[] = {
						0x27, 0x1d, 0x2d, 0x31, 0x35, 0x29, 0x19, 0x38,
						0x39, 0x25, 0x15, 0x34, 0x0d, 0x2c, 0x1c, 0x17,
						0x1b, 0x23, 0x13, 0x32, 0x0b, 0x2a, 0x1a, 0x3a,
						0x33, 0x26, 0x16, 0x36, 0x0e, 0x2e, 0x1e, 0x2b
					};
					// Unbalanced 6-bit groups invert and flip disparity; D.7 only inverts.
					const uint32_t unbalanced = 0xe9818117UL;
					const bool changes = (unbalanced & (static_cast<uint32_t>(1) << x)) != 0;
					uint8_t code = negative[x];
					if (disparity == Disparity::Positive && (changes || x == 7)) code ^= 0x3f;
					if (changes) Flip(disparity);
					return code;
				}

				static uint8_t EncodeFour(const uint8_t x, const uint8_t y, Disparity& disparity)
				{
					static const uint8_t negative[] = { 0x0b, 0x09, 0x05, 0x0c, 0x0d, 0x0a, 0x06, 0x0e };
					const bool positive = disparity == Disparity::Positive;
					const bool alternate = y == 7 && ((!positive && (x == 17 || x == 18 || x == 20)) ||
						(positive && (x == 11 || x == 13 || x == 14)));
					uint8_t code = alternate ? 0x07 : negative[y];
					if (positive && (y == 0 || y == 3 || y == 4 || y == 7)) code ^= 0x0f;
					if (y == 0 || y == 4 || y == 7) Flip(disparity);
					return code;
				}
			};
		}
	}
}

#endif
