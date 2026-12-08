#ifndef _MICRO_PRIMITIVE_ENCODING_COBS_h
#define _MICRO_PRIMITIVE_ENCODING_COBS_h

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace MicroPrimitive
{
	namespace Encoding
	{
		namespace Cobs
		{
			enum class StatusEnum : uint8_t
			{
				Ok,
				InvalidArgument,
				OutputTooSmall,
				InvalidEncoding,
				SizeOverflow
			};

			struct Result
			{
				StatusEnum Code;
				size_t Length;

				constexpr bool IsSuccess() const
				{
					return Code == StatusEnum::Ok;
				}
			};

			// Consistent Overhead Byte Stuffing (COBS) encodes payloads without zero bytes.
			// Does not append a zero delimiter; decode supports in-place operation.
			// Default decoding is single-pass; Decode<true> validates before writing.
			class Codec
			{
			public:
				static constexpr Result GetEncodedBufferSize(const size_t length)
				{
					return length > static_cast<size_t>(-1) - (length / 254 + 1) ?
						Result{ StatusEnum::SizeOverflow, 0 } : Result{ StatusEnum::Ok, length + length / 254 + 1 };
				}

				static Result Encode(const void* data, const size_t length, void* output, const size_t capacity)
				{
					if ((data == nullptr && length != 0) || output == nullptr)
					{
						return { StatusEnum::InvalidArgument, 0 };
					}
					const auto required = GetEncodedBufferSize(length);
					if (!required.IsSuccess()) return required;
					if (capacity < required.Length)
					{
						return { StatusEnum::OutputTooSmall, 0 };
					}

					auto encoded = static_cast<uint8_t*>(output);
					if (length == 0)
					{
						encoded[0] = 1;
						return { StatusEnum::Ok, 1 };
					}

					auto read = static_cast<const uint8_t*>(data);
					const auto end = read + length;
					auto header = encoded;
					auto write = encoded + 1;
					uint8_t code = 1;
					do
					{
						const uint8_t value = *read++;
						if (value != 0)
						{
							*write++ = value;
							if (++code != UINT8_MAX) continue;
						}
						*header = code;
						header = write++;
						code = 1;
					} while (read != end);
					*header = code;
					return { StatusEnum::Ok, static_cast<size_t>(write - encoded) };
				}

				template<bool Validate = false>
				static Result Decode(const void* data, const size_t length, void* output, const size_t capacity)
				{
					if (data == nullptr || (output == nullptr && capacity != 0))
					{
						return { StatusEnum::InvalidArgument, 0 };
					}
					if (length == 0) return { StatusEnum::InvalidEncoding, 0 };

					const auto input = static_cast<const uint8_t*>(data);
					if (Validate)
					{
						const auto validation = ValidatePacket(input, length);
						if (!validation.IsSuccess()) return validation;
						if (capacity < validation.Length) return { StatusEnum::OutputTooSmall, 0 };
					}

					const auto end = input + length;
					auto read = input;
					const auto decoded = static_cast<uint8_t*>(output);
					auto write = decoded;
					size_t remainingCapacity = capacity;
					do
					{
						const uint8_t code = *read++;
						const uint8_t count = static_cast<uint8_t>(code - 1);
						if (!Validate && (code == 0 || count > static_cast<size_t>(end - read)))
						{
							return { StatusEnum::InvalidEncoding, 0 };
						}
						const bool zero = code != UINT8_MAX && read + count != end;
						if (!Validate)
						{
							const size_t needed = static_cast<size_t>(count) + zero;
							if (needed > remainingCapacity) return { StatusEnum::OutputTooSmall, 0 };
							remainingCapacity -= needed;
						}
						if (count != 0)
						{
							memmove(write, read, count);
							write += count;
							read += count;
						}
						if (zero) *write++ = 0;
					} while (read != end);
					return { StatusEnum::Ok, decoded == nullptr ? 0 : static_cast<size_t>(write - decoded) };
				}

				template<bool Validate = false>
				static Result DecodeInPlace(void* buffer, const size_t length)
				{
					return Decode<Validate>(buffer, length, buffer, length);
				}

			private:
				static Result ValidatePacket(const uint8_t* input, const size_t length)
				{
					size_t read = 0;
					size_t decodedLength = length;
					while (read < length)
					{
						const uint8_t code = input[read++];
						const uint8_t count = static_cast<uint8_t>(code - 1);
						if (code == 0 || count > length - read ||
							(count != 0 && memchr(input + read, 0, count) != nullptr))
						{
							return { StatusEnum::InvalidEncoding, 0 };
						}
						read += count;
						if (code == UINT8_MAX || read == length) --decodedLength;
					}
					return { StatusEnum::Ok, decodedLength };
				}
			};
		}
	}
}

#endif
