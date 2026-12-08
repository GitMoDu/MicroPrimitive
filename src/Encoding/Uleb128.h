#ifndef _MICRO_PRIMITIVE_ENCODING_ULEB128_h
#define _MICRO_PRIMITIVE_ENCODING_ULEB128_h

#include <stddef.h>
#include <stdint.h>

namespace MicroPrimitive
{
	namespace Encoding
	{
		// Unsigned Little Endian Base 128 (ULEB128) integer encoding.
		// Supports unsigned 8-, 16-, 32- and 64-bit values, encoded in 7-bit groups.
		// Encoding is shortest-form; decoding accepts bounded non-minimal encodings.
		namespace Uleb128
		{
			namespace Detail
			{
				template<typename T> struct Uleb128Supported { static constexpr bool Value = false; };
				template<> struct Uleb128Supported<uint8_t> { static constexpr bool Value = true; };
				template<> struct Uleb128Supported<uint16_t> { static constexpr bool Value = true; };
				template<> struct Uleb128Supported<uint32_t> { static constexpr bool Value = true; };
				template<> struct Uleb128Supported<uint64_t> { static constexpr bool Value = true; };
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
				static_assert(Detail::Uleb128Supported<T>::Value, "ULEB128 requires uint8_t, uint16_t, uint32_t or uint64_t");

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
					size_t length = 1;
					T remaining = value;
					while (remaining >= 128)
					{
						remaining = static_cast<T>(remaining >> 7);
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
					T remaining = value;
					for (size_t i = 0; i < length; ++i)
					{
						const uint8_t part = static_cast<uint8_t>(remaining & 0x7f);
						remaining = static_cast<T>(remaining >> 7);
						bytes[i] = static_cast<uint8_t>(part | (remaining != 0 ? 0x80 : 0));
					}
					return { StatusEnum::Ok, length, value };
				}

				static Result Decode(const void* data, const size_t length)
				{
					if (data == nullptr && length != 0) return { StatusEnum::InvalidArgument, 0, 0 };
					const auto bytes = static_cast<const uint8_t*>(data);
					T value = 0;
					for (size_t i = 0; i < MaxEncodedSize; ++i)
					{
						if (i == length) return { StatusEnum::Truncated, 0, 0 };
						const uint8_t byte = bytes[i];
						const uint8_t part = byte & 0x7f;
						const unsigned shift = static_cast<unsigned>(i * 7);
						if (static_cast<T>(part) > static_cast<T>(static_cast<T>(~static_cast<T>(0)) >> shift))
						{
							return { StatusEnum::Overflow, 0, 0 };
						}
						value = static_cast<T>(value | static_cast<T>(static_cast<T>(part) << shift));
						if ((byte & 0x80) == 0) return { StatusEnum::Ok, i + 1, value };
					}
					return { StatusEnum::Overflow, 0, 0 };
				}
			};
		}
	}
}

#endif
