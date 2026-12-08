#ifndef _MICRO_PRIMITIVE_LINE_CODING_FOUR_B_FIVE_B_h
#define _MICRO_PRIMITIVE_LINE_CODING_FOUR_B_FIVE_B_h

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

namespace MicroPrimitive
{
	namespace LineCoding
	{
		namespace FourBFiveB
		{
			// Four-bit/five-bit (4B/5B) line coding maps each 4-bit data symbol to a
			// 5-bit codeword. Byte buffers are packed MSB-first with zero tail padding.
			// Codebooks select the data mapping; framing and physical signaling are external.
			namespace Detail
			{
				static constexpr unsigned DataBits = 4;
				static constexpr unsigned SymbolBits = 5;
				static constexpr unsigned DataSymbolCount = 1U << DataBits;
				static constexpr unsigned SymbolCount = 1U << SymbolBits;
				static constexpr uint8_t DataMask = DataSymbolCount - 1;
				static constexpr uint8_t SymbolMask = SymbolCount - 1;
				static constexpr uint8_t InvalidSymbol = UINT8_MAX;
				static constexpr unsigned ByteBits = CHAR_BIT;
				static constexpr unsigned SymbolsPerByte = ByteBits / DataBits;
				static constexpr unsigned EncodedBitsPerByte = SymbolsPerByte * SymbolBits;
				static constexpr size_t InputBytesPerBlock = DataBits;
				static constexpr size_t EncodedBytesPerBlock = SymbolBits;
			}

			// Standard data codebook; control symbols are not emitted.
			struct StandardCodebook
			{
				static uint8_t EncodeSymbol(const uint8_t nibble)
				{
					static const uint8_t symbols[Detail::DataSymbolCount] =
					{
						30, 9, 20, 21, 10, 11, 14, 15, 18, 19, 22, 23, 26, 27, 28, 29
					};
					return symbols[nibble];
				}

				static uint8_t DecodeSymbol(const uint8_t symbol)
				{
					static const uint8_t nibbles[Detail::SymbolCount] =
					{
						Detail::InvalidSymbol, Detail::InvalidSymbol, Detail::InvalidSymbol, Detail::InvalidSymbol,
						Detail::InvalidSymbol, Detail::InvalidSymbol, Detail::InvalidSymbol, Detail::InvalidSymbol,
						Detail::InvalidSymbol, 1, 4, 5, Detail::InvalidSymbol, Detail::InvalidSymbol, 6, 7,
						Detail::InvalidSymbol, Detail::InvalidSymbol, 8, 9, 2, 3, 10, 11,
						Detail::InvalidSymbol, Detail::InvalidSymbol, 12, 13, 14, 15, 0, Detail::InvalidSymbol
					};
					return nibbles[symbol];
				}
			};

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

			// Packed encoder and decoder; the standard codebook is selected by default.
			template<typename Codebook = StandardCodebook>
			class Codec : public Codebook
			{
			public:
				static uint8_t Encode(const uint8_t nibble)
				{
					return Codebook::EncodeSymbol(nibble & Detail::DataMask);
				}

				static uint8_t DecodeSymbol(const uint8_t symbol)
				{
					return symbol < Detail::SymbolCount ? Codebook::DecodeSymbol(symbol) : Detail::InvalidSymbol;
				}

				static constexpr Result GetEncodedBufferSize(const size_t length)
				{
					return length > SIZE_MAX - (length / Detail::InputBytesPerBlock + (length % Detail::InputBytesPerBlock != 0)) ?
						Result{ StatusEnum::SizeOverflow, 0 } :
						Result{ StatusEnum::Ok, length + length / Detail::InputBytesPerBlock + (length % Detail::InputBytesPerBlock != 0) };
				}

				static Result Encode(const void* data, const size_t length, void* output, const size_t capacity)
				{
					if ((data == nullptr && length != 0) || (output == nullptr && capacity != 0))
					{
						return { StatusEnum::InvalidArgument, 0 };
					}
					const auto required = GetEncodedBufferSize(length);
					if (!required.IsSuccess()) return required;
					if (capacity < required.Length) return { StatusEnum::OutputTooSmall, 0 };

					const auto input = static_cast<const uint8_t*>(data);
					auto encoded = static_cast<uint8_t*>(output);
					uint16_t pending = 0;
					uint8_t bits = 0;
					for (size_t i = 0; i < length; ++i)
					{
						const uint16_t symbols = static_cast<uint16_t>(Encode(input[i] >> Detail::DataBits) << Detail::SymbolBits) |
							Encode(input[i] & Detail::DataMask);
						pending = static_cast<uint16_t>((pending << Detail::EncodedBitsPerByte) | symbols);
						bits += Detail::EncodedBitsPerByte;
						*encoded++ = static_cast<uint8_t>(pending >> (bits - Detail::ByteBits));
						bits -= Detail::ByteBits;
						if (bits == Detail::ByteBits)
						{
							*encoded++ = static_cast<uint8_t>(pending);
							bits = 0;
						}
					}
					if (bits != 0) *encoded = static_cast<uint8_t>(pending << (Detail::ByteBits - bits));
					return required;
				}

				static Result Decode(const void* data, const size_t length, void* output, const size_t capacity)
				{
					if ((data == nullptr && length != 0) || (output == nullptr && capacity != 0))
					{
						return { StatusEnum::InvalidArgument, 0 };
					}
					// Whole payload bytes produce 0, 2, 3 or 4 tail bytes, never one.
					if (length % Detail::EncodedBytesPerBlock == 1) return { StatusEnum::InvalidEncoding, 0 };
					const size_t decodedLength = (length / Detail::EncodedBytesPerBlock) * Detail::InputBytesPerBlock +
						(length % Detail::EncodedBytesPerBlock == 0 ? 0 : length % Detail::EncodedBytesPerBlock - 1);
					if (capacity < decodedLength) return { StatusEnum::OutputTooSmall, 0 };

					const auto input = static_cast<const uint8_t*>(data);
					auto decoded = static_cast<uint8_t*>(output);
					uint16_t pending = 0;
					uint8_t bits = 0;
					size_t read = 0;
					for (size_t i = 0; i < decodedLength; ++i)
					{
						while (bits < Detail::EncodedBitsPerByte)
						{
							pending = static_cast<uint16_t>((pending << Detail::ByteBits) | input[read++]);
							bits += Detail::ByteBits;
						}
						bits -= Detail::EncodedBitsPerByte;
						const uint16_t symbols = static_cast<uint16_t>(pending >> bits);
						const uint8_t high = DecodeSymbol(static_cast<uint8_t>((symbols >> Detail::SymbolBits) & Detail::SymbolMask));
						const uint8_t low = DecodeSymbol(static_cast<uint8_t>(symbols & Detail::SymbolMask));
						if (high == Detail::InvalidSymbol || low == Detail::InvalidSymbol) return { StatusEnum::InvalidEncoding, 0 };
						decoded[i] = static_cast<uint8_t>((high << Detail::DataBits) | low);
					}
					if (bits != 0 && (pending & ((1U << bits) - 1)) != 0)
					{
						return { StatusEnum::InvalidEncoding, 0 };
					}
					return { StatusEnum::Ok, decodedLength };
				}
			};
		}
	}
}

#endif
