#ifndef _MICRO_PRIMITIVE_LINE_CODING_MANCHESTER_h
#define _MICRO_PRIMITIVE_LINE_CODING_MANCHESTER_h

#include <stddef.h>
#include <stdint.h>

namespace MicroPrimitive
{
	namespace LineCoding
	{
		// Manchester line coding: each input bit becomes two opposite half-bit cells.
		namespace Manchester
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

			// Packed MSB-first output doubles byte length; this codec does not drive a waveform.
			// Default maps 0 to 01 and 1 to 10; ReversePolarity selects the opposite convention.
			template<bool ReversePolarity = false>
			class Codec
			{
			private:
				static constexpr size_t EncodedBytesPerByte = 2;
				static constexpr unsigned NibbleBits = 4;
				static constexpr uint8_t NibbleMask = 0x0fU;
				static constexpr uint8_t AlternatingCellMask = 0x55U;
				static constexpr uint8_t TwoBitGroupMask = 0x33U;

			public:
				static constexpr Result GetEncodedBufferSize(const size_t length)
				{
					return length > SIZE_MAX / EncodedBytesPerByte ?
						Result{ StatusEnum::SizeOverflow, 0 } : Result{ StatusEnum::Ok, length * EncodedBytesPerByte };
				}

				static Result Encode(const void* data, const size_t length, void* output, const size_t capacity)
				{
					if ((data == nullptr && length != 0) || (output == nullptr && capacity != 0))
					{
						return { StatusEnum::InvalidArgument, 0 };
					}
					const auto required = GetEncodedBufferSize(length);
					if (!required.IsSuccess()) return required;
					if (capacity < required.Length)
					{
						return { StatusEnum::OutputTooSmall, 0 };
					}

					const auto input = static_cast<const uint8_t*>(data);
					auto encoded = static_cast<uint8_t*>(output);
					for (size_t i = 0; i < length; ++i)
					{
						encoded[i * EncodedBytesPerByte] = EncodeNibble(static_cast<uint8_t>(input[i] >> NibbleBits));
						encoded[i * EncodedBytesPerByte + 1] = EncodeNibble(static_cast<uint8_t>(input[i] & NibbleMask));
					}
					return { StatusEnum::Ok, required.Length };
				}

				static Result Decode(const void* data, const size_t length, void* output, const size_t capacity)
				{
					if ((data == nullptr && length != 0) || (output == nullptr && capacity != 0))
					{
						return { StatusEnum::InvalidArgument, 0 };
					}
					if ((length % EncodedBytesPerByte) != 0)
					{
						return { StatusEnum::InvalidEncoding, 0 };
					}

					const size_t decodedLength = length / EncodedBytesPerByte;
					if (capacity < decodedLength || (output == nullptr && decodedLength != 0))
					{
						return { StatusEnum::OutputTooSmall, 0 };
					}

					const auto encoded = static_cast<const uint8_t*>(data);
					auto decoded = static_cast<uint8_t*>(output);
					for (size_t i = 0; i < decodedLength; ++i)
					{
						uint8_t high;
						uint8_t low;
						if (!DecodeNibble(encoded[i * EncodedBytesPerByte], high) ||
							!DecodeNibble(encoded[i * EncodedBytesPerByte + 1], low))
						{
							return { StatusEnum::InvalidEncoding, 0 };
						}
						decoded[i] = static_cast<uint8_t>((high << NibbleBits) | low);
					}
					return { StatusEnum::Ok, decodedLength };
				}

			private:
				static uint8_t EncodeNibble(const uint8_t nibble)
				{
					// Spread the four input bits into the first cell of each encoded pair.
					const uint8_t upper = static_cast<uint8_t>(
						((nibble & (1U << 3)) << NibbleBits) |
						((nibble & (1U << 2)) << 3) |
						((nibble & (1U << 1)) << 2) |
						((nibble & 1U) << 1));
					const uint8_t lower = static_cast<uint8_t>((static_cast<uint8_t>(~upper) >> 1) & AlternatingCellMask);
					const uint8_t encoded = static_cast<uint8_t>(upper | lower);
					return ReversePolarity ? static_cast<uint8_t>(~encoded) : encoded;
				}

				static bool DecodeNibble(const uint8_t encoded, uint8_t& nibble)
				{
					if (((encoded ^ (encoded >> 1)) & AlternatingCellMask) != AlternatingCellMask)
					{
						return false;
					}
					const uint8_t normalized = ReversePolarity ? static_cast<uint8_t>(~encoded) : encoded;

					uint8_t compacted = static_cast<uint8_t>((normalized >> 1) & AlternatingCellMask);
					compacted = static_cast<uint8_t>((compacted | (compacted >> 1)) & TwoBitGroupMask);
					compacted = static_cast<uint8_t>((compacted | (compacted >> 2)) & NibbleMask);
					nibble = compacted;
					return true;
				}
			};
		}
	}
}

#endif