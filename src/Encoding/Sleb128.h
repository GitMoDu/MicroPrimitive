#ifndef _MICRO_PRIMITIVE_ENCODING_SLEB128_h
#define _MICRO_PRIMITIVE_ENCODING_SLEB128_h

#include <stddef.h>
#include <stdint.h>

namespace MicroPrimitive
{
	namespace Encoding
	{
		// Signed Little Endian Base 128 (SLEB128) integer encoding.
		// Encoding is shortest-form; decoding accepts bounded non-minimal encodings.
		namespace Sleb128
		{
			namespace Detail
			{
				template<typename T> struct Sleb128Traits { static constexpr bool Supported = false; };
				template<> struct Sleb128Traits<int8_t> { static constexpr bool Supported = true; using Unsigned = uint8_t; using Wide = uint32_t; };
				template<> struct Sleb128Traits<int16_t> { static constexpr bool Supported = true; using Unsigned = uint16_t; using Wide = uint32_t; };
				template<> struct Sleb128Traits<int32_t> { static constexpr bool Supported = true; using Unsigned = uint32_t; using Wide = uint32_t; };
				template<> struct Sleb128Traits<int64_t> { static constexpr bool Supported = true; using Unsigned = uint64_t; using Wide = uint64_t; };
			}

			enum class StatusEnum : uint8_t
			{
				Ok,
				InvalidArgument,
				OutputTooSmall,
				Truncated,
				Overflow
			};

			template<typename T>
			class Codec
			{
				static_assert(Detail::Sleb128Traits<T>::Supported, "SLEB128 requires int8_t, int16_t, int32_t or int64_t");
				using Unsigned = typename Detail::Sleb128Traits<T>::Unsigned;
				using Wide = typename Detail::Sleb128Traits<T>::Wide;

			public:
				struct Result
				{
					StatusEnum Code;
					size_t Length;
					T Value;

					constexpr bool IsSuccess() const { return Code == StatusEnum::Ok; }
				};

				static constexpr size_t MaxEncodedSize = (sizeof(T) * 8 + 6) / 7;

				static size_t GetEncodedSize(const T value)
				{
					const bool negative = value < 0;
					// Use the complemented magnitude so even the minimum value is representable.
					Unsigned remaining = negative ? static_cast<Unsigned>(-(value + 1)) : static_cast<Unsigned>(value);
					size_t length = 1;
					while (remaining >= 64)
					{
						remaining = static_cast<Unsigned>(remaining >> 7);
						++length;
					}
					return length;
				}

				static Result Encode(const T value, void* output, const size_t capacity)
				{
					if (output == nullptr && capacity != 0) return { StatusEnum::InvalidArgument, 0, 0 };
					const size_t length = GetEncodedSize(value);
					if (capacity < length) return { StatusEnum::OutputTooSmall, 0, 0 };
					auto bytes = static_cast<uint8_t*>(output);
					const bool negative = value < 0;
					Unsigned remaining = negative ? static_cast<Unsigned>(-(value + 1)) : static_cast<Unsigned>(value);
					for (size_t i = 0; i < length; ++i)
					{
						const uint8_t part = static_cast<uint8_t>((remaining & 0x7f) ^ (negative ? 0x7f : 0));
						remaining = static_cast<Unsigned>(remaining >> 7);
						bytes[i] = static_cast<uint8_t>(part | (i + 1 < length ? 0x80 : 0));
					}
					return { StatusEnum::Ok, length, value };
				}

				static Result Decode(const void* data, const size_t length)
				{
					if (data == nullptr && length != 0) return { StatusEnum::InvalidArgument, 0, 0 };
					const auto bytes = static_cast<const uint8_t*>(data);
					const unsigned bits = sizeof(T) * 8;
					Wide value = 0;
					for (size_t i = 0; i < MaxEncodedSize; ++i)
					{
						if (i == length) return { StatusEnum::Truncated, 0, 0 };
						const uint8_t byte = bytes[i];
						const uint8_t part = byte & 0x7f;
						const unsigned shift = static_cast<unsigned>(i * 7);
						const unsigned available = bits - shift;
						const uint8_t mask = available < 7 ? static_cast<uint8_t>(0x7f >> (7 - available)) : 0x7f;
						if (available < 7)
						{
							const bool sign = (part & (static_cast<uint8_t>(1U << (available - 1)))) != 0;
							if ((part & static_cast<uint8_t>(0x7f ^ mask)) != (sign ? static_cast<uint8_t>(0x7f ^ mask) : 0))
								return { StatusEnum::Overflow, 0, 0 };
						}
						value |= static_cast<Wide>(part & mask) << shift;
						if ((byte & 0x80) == 0)
						{
							if ((part & 0x40) == 0) return { StatusEnum::Ok, i + 1, static_cast<T>(value) };
							const Wide valueMask = available < 7
								? static_cast<Wide>(static_cast<Unsigned>(~static_cast<Unsigned>(0)))
								: (static_cast<Wide>(1) << (shift + 7)) - 1;
							const T complement = static_cast<T>((~value) & valueMask);
							return { StatusEnum::Ok, i + 1, static_cast<T>(-1 - complement) };
						}
					}
					return { StatusEnum::Overflow, 0, 0 };
				}
			};
		}
	}
}

#endif
