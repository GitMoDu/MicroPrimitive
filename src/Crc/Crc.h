#ifndef _MICRO_PRIMITIVE_CRC_CRC_h
#define _MICRO_PRIMITIVE_CRC_CRC_h

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

namespace MicroPrimitive
{
	namespace Crc
	{
		// Cyclic redundancy check (CRC) over bytes, for accidental error detection.
		// Configurable 8-, 16-, 32- or 64-bit polynomial, initial state and final XOR.
		// Reflected mode applies to both input and output; streaming and snapshots are supported.
		namespace Generic
		{
			namespace Detail
			{
				template <typename State> struct CrcWidth;

				template <> struct CrcWidth<uint8_t>
				{
					static constexpr unsigned Bits = sizeof(uint8_t) * CHAR_BIT;
				};

				template <> struct CrcWidth<uint16_t>
				{
					static constexpr unsigned Bits = sizeof(uint16_t) * CHAR_BIT;
				};

				template <> struct CrcWidth<uint32_t>
				{
					static constexpr unsigned Bits = sizeof(uint32_t) * CHAR_BIT;
				};

				template <> struct CrcWidth<uint64_t>
				{
					static constexpr unsigned Bits = sizeof(uint64_t) * CHAR_BIT;
				};

				static constexpr uint16_t CcittPolynomial = 0x1021U;
			}

			// Polynomial uses normal notation with the leading x^width term omitted.
			// Reflected selects both reflected input and reflected output.
			template <typename State, State Polynomial, State Initial = 0,
				State XorOut = 0, bool Reflected = false>
			class Calculator
			{
			private:
				State CurrentState = InitialState();

			public:
				using SavedState = Calculator;

				constexpr Calculator() = default;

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
					CurrentState = InitialState();
				}

				void Update(const void* data, const size_t length)
				{
					auto bytes = static_cast<const uint8_t*>(data);
					size_t remaining = length;
					while (remaining != 0)
					{
						MixByte(*bytes++);
						--remaining;
					}
				}

				State Digest() const
				{
					return static_cast<State>(CurrentState ^ XorOut);
				}

				static State Checksum(const void* data, const size_t length)
				{
					Calculator crc;
					crc.Update(data, length);
					return crc.Digest();
				}

			private:
				using Arithmetic = decltype(State{} + 0U);
				static constexpr unsigned Bits = Detail::CrcWidth<State>::Bits;
				static constexpr unsigned ByteBits = CHAR_BIT;
				static constexpr unsigned NibbleBits = ByteBits / 2;
				static constexpr uint8_t AlternatingBitMask = 0x55U;
				static constexpr uint8_t AlternatingPairMask = 0x33U;
				static constexpr unsigned PairSpreadShift = 6;
				static constexpr unsigned NibbleSpreadShift = 3;
				static constexpr unsigned ProductHighShift = 12;
				static constexpr uint32_t SpreadPairMask = 0x0303UL;
				static constexpr uint32_t SpreadNibbleMask = 0x1111UL;
				static constexpr uint32_t CompactPairMask = 0x03030303UL;
				static constexpr uint32_t CompactQuadMask = 0x000f000fUL;
				static constexpr uint32_t ProductCoefficientMask = 0x01111111UL;
				static constexpr unsigned CcittHighShift = 12;
				static constexpr unsigned CcittMiddleShift = 5;
				static_assert((Polynomial & 1U) != 0, "CRC polynomial must have a nonzero constant term");

				static constexpr uint8_t SwapPairs(const uint8_t value)
				{
					return static_cast<uint8_t>(((value & AlternatingBitMask) << 1) | ((value >> 1) & AlternatingBitMask));
				}

				static constexpr uint8_t SwapQuads(const uint8_t value)
				{
					return static_cast<uint8_t>(((value & AlternatingPairMask) << 2) | ((value >> 2) & AlternatingPairMask));
				}

				static constexpr uint8_t ReverseByte(const uint8_t value)
				{
					return static_cast<uint8_t>((SwapQuads(SwapPairs(value)) << NibbleBits) |
						(SwapQuads(SwapPairs(value)) >> NibbleBits));
				}

				static constexpr State Reverse(const State value, const unsigned remaining, const State result = 0)
				{
					return remaining == 0 ? result :
						Reverse(static_cast<State>(Arithmetic{ value } >> ByteBits), remaining - ByteBits,
							static_cast<State>((Arithmetic{ result } << ByteBits) | ReverseByte(static_cast<uint8_t>(value))));
				}

				static constexpr State InitialState()
				{
					return Reflected ? Reverse(Initial, Bits) : Initial;
				}

				// Compile-time carryless byte multiplication: spaced coefficients prevent carries.
				static constexpr uint32_t SpreadPairs(const uint8_t value)
				{
					return (uint32_t{ value } | (uint32_t{ value } << PairSpreadShift)) & SpreadPairMask;
				}

				static constexpr uint32_t SpreadNibble(const uint8_t value)
				{
					return (SpreadPairs(value) | (SpreadPairs(value) << NibbleSpreadShift)) & SpreadNibbleMask;
				}

				static constexpr uint32_t CompactPairs(const uint32_t value)
				{
					return (value | (value >> NibbleSpreadShift)) & CompactPairMask;
				}

				static constexpr uint32_t CompactQuads(const uint32_t value)
				{
					return (CompactPairs(value) | (CompactPairs(value) >> PairSpreadShift)) & CompactQuadMask;
				}

				static constexpr uint8_t MultiplyNibble(const uint8_t a, const uint8_t b)
				{
					return static_cast<uint8_t>(CompactQuads((SpreadNibble(a) * SpreadNibble(b)) & ProductCoefficientMask) |
						(CompactQuads((SpreadNibble(a) * SpreadNibble(b)) & ProductCoefficientMask) >> ProductHighShift));
				}

				static constexpr uint16_t MultiplyByte(const uint8_t a, const uint8_t b)
				{
					return static_cast<uint16_t>(MultiplyNibble(a, b) ^
						((unsigned{ MultiplyNibble(static_cast<uint8_t>(a ^ (a >> NibbleBits)),
						static_cast<uint8_t>(b ^ (b >> NibbleBits))) } ^ MultiplyNibble(a, b) ^
							MultiplyNibble(a >> NibbleBits, b >> NibbleBits)) << NibbleBits) ^
						(unsigned{ MultiplyNibble(a >> NibbleBits, b >> NibbleBits) } << ByteBits));
				}

				static constexpr uint8_t Divisor = static_cast<uint8_t>(ReverseByte(
					static_cast<uint8_t>(Polynomial >> (Bits - ByteBits))) << 1);
				static constexpr uint8_t DivisorSquared = static_cast<uint8_t>(MultiplyByte(Divisor, Divisor));
				static constexpr uint8_t DivisorFourth = static_cast<uint8_t>(MultiplyByte(DivisorSquared, DivisorSquared));
				// (1+c)^-1 = (1+c)(1+c^2)(1+c^4) modulo x^8, since c has no constant term.
				static constexpr uint8_t Reciprocal = static_cast<uint8_t>(MultiplyByte(
					static_cast<uint8_t>(MultiplyByte(1U ^ Divisor, 1U ^ DivisorSquared)), 1U ^ DivisorFourth));

				static constexpr uint8_t Quotient(const uint8_t value)
				{
					return ReverseByte(static_cast<uint8_t>(MultiplyByte(ReverseByte(value), Reciprocal)));
				}

				static constexpr State PolynomialProduct(const uint8_t factor, const unsigned offset = 0)
				{
					return offset == Bits ? State{ 0 } : static_cast<State>(
						(Arithmetic{ MultiplyByte(static_cast<uint8_t>(Polynomial >> offset), factor) } << offset) ^
						PolynomialProduct(factor, offset + ByteBits));
				}

				template <uint8_t Input>
				struct Coefficient
				{
					static constexpr State Normal = PolynomialProduct(Quotient(Reflected ? ReverseByte(Input) : Input));
					static constexpr State Value = Reflected ? Reverse(Normal, Bits) : Normal;
				};

				static constexpr uint8_t ShiftByte(const uint8_t value, const int right)
				{
					return static_cast<uint8_t>(right >= 0 ? unsigned{ value } >> right : unsigned{ value } << -right);
				}

				template <unsigned Byte, int Shift>
				static uint8_t Diagonal(const uint8_t feedback)
				{
					// Group all input/output connections having the same displacement into one byte operation.
					// Each coefficient corresponds to one set bit in the feedback byte.
					constexpr unsigned Offset = (Byte % (Bits / ByteBits)) * ByteBits;
					constexpr uint8_t Mask =
						(ShiftByte(static_cast<uint8_t>(Coefficient<0x01>::Value >> Offset), Shift) & 0x01U) |
						(ShiftByte(static_cast<uint8_t>(Coefficient<0x02>::Value >> Offset), Shift) & 0x02U) |
						(ShiftByte(static_cast<uint8_t>(Coefficient<0x04>::Value >> Offset), Shift) & 0x04U) |
						(ShiftByte(static_cast<uint8_t>(Coefficient<0x08>::Value >> Offset), Shift) & 0x08U) |
						(ShiftByte(static_cast<uint8_t>(Coefficient<0x10>::Value >> Offset), Shift) & 0x10U) |
						(ShiftByte(static_cast<uint8_t>(Coefficient<0x20>::Value >> Offset), Shift) & 0x20U) |
						(ShiftByte(static_cast<uint8_t>(Coefficient<0x40>::Value >> Offset), Shift) & 0x40U) |
						(ShiftByte(static_cast<uint8_t>(Coefficient<0x80>::Value >> Offset), Shift) & 0x80U);
					return ShiftByte(static_cast<uint8_t>(feedback & Mask), -Shift);
				}

				template <unsigned Byte>
				static State OutputByte(const uint8_t feedback)
				{
					// Enumerate all possible displacements between bits of a byte.
					return Byte >= Bits / ByteBits ? State{ 0 } : static_cast<State>(Arithmetic{ static_cast<uint8_t>(
						Diagonal<Byte, -7>(feedback) ^ Diagonal<Byte, -6>(feedback) ^ Diagonal<Byte, -5>(feedback) ^
						Diagonal<Byte, -4>(feedback) ^ Diagonal<Byte, -3>(feedback) ^ Diagonal<Byte, -2>(feedback) ^
						Diagonal<Byte, -1>(feedback) ^ Diagonal<Byte, 0>(feedback) ^ Diagonal<Byte, 1>(feedback) ^
						Diagonal<Byte, 2>(feedback) ^ Diagonal<Byte, 3>(feedback) ^ Diagonal<Byte, 4>(feedback) ^
						Diagonal<Byte, 5>(feedback) ^ Diagonal<Byte, 6>(feedback) ^ Diagonal<Byte, 7>(feedback)) }
					<< ((Byte % (Bits / ByteBits)) * ByteBits));
				}

				static State ByteRemainder(const uint8_t feedback)
				{
					// Enumerate output byte positions through the largest supported 64-bit state.
					return static_cast<State>(OutputByte<0>(feedback) | OutputByte<1>(feedback) |
						OutputByte<2>(feedback) | OutputByte<3>(feedback) | OutputByte<4>(feedback) |
						OutputByte<5>(feedback) | OutputByte<6>(feedback) | OutputByte<7>(feedback));
				}

				void MixByte(const uint8_t byte)
				{
					if (Reflected)
					{
						const auto feedback = static_cast<uint8_t>(CurrentState ^ byte);
						CurrentState = static_cast<State>((Arithmetic{ CurrentState } >> ByteBits) ^ ByteRemainder(feedback));
					}
					else if (Bits == Detail::CrcWidth<uint16_t>::Bits && Polynomial == Detail::CcittPolynomial)
					{
						// Factor the byte transform for CCITT into byte-sized XORs.
						auto feedback = static_cast<uint8_t>((Arithmetic{ CurrentState } >> ByteBits) ^ byte);
						feedback ^= feedback >> NibbleBits;
						CurrentState = static_cast<State>((Arithmetic{ CurrentState } << ByteBits) ^
							(Arithmetic{ feedback } << CcittHighShift) ^ (Arithmetic{ feedback } << CcittMiddleShift) ^ feedback);
					}
					else
					{
						const auto feedback = static_cast<uint8_t>((Arithmetic{ CurrentState } >> (Bits - ByteBits)) ^ byte);
						CurrentState = static_cast<State>((Arithmetic{ CurrentState } << ByteBits) ^ ByteRemainder(feedback));
					}
				}
			};
		}

		namespace Crc8Autosar
		{
			// CRC-8/AUTOSAR: polynomial 0x2f, non-reflected.
			static constexpr uint8_t Polynomial = 0x2fU;
			using Calculator = Generic::Calculator<uint8_t, Polynomial, UINT8_MAX, UINT8_MAX>;
		}

		namespace Crc16Ibm3740
		{
			// CRC-16/IBM-3740 (CCITT-FALSE): polynomial 0x1021, non-reflected.
			using Calculator = Generic::Calculator<uint16_t, Generic::Detail::CcittPolynomial, UINT16_MAX>;
		}

		namespace Crc16T10Dif
		{
			// CRC-16/T10-DIF: polynomial 0x8bb7, non-reflected.
			static constexpr uint16_t Polynomial = 0x8bb7U;
			using Calculator = Generic::Calculator<uint16_t, Polynomial>;
		}

		namespace Crc32C
		{
			// CRC-32/ISCSI (CRC-32C or Castagnoli): polynomial 0x1edc6f41, reflected.
			static constexpr uint32_t Polynomial = 0x1edc6f41UL;
			using Calculator = Generic::Calculator<uint32_t, Polynomial, UINT32_MAX, UINT32_MAX, true>;
		}

		namespace Crc64Ecma182
		{
			// CRC-64/ECMA-182: polynomial 0x42f0e1eba9ea3693, non-reflected.
			static constexpr uint64_t Polynomial = 0x42f0e1eba9ea3693ULL;
			using Calculator = Generic::Calculator<uint64_t, Polynomial>;
		}
	}
}

#endif
