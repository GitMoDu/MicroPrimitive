#ifndef _MICRO_PRIMITIVE_CHECKSUM_FLETCHER_h
#define _MICRO_PRIMITIVE_CHECKSUM_FLETCHER_h

#include <limits.h>
#include <stddef.h>
#include <stdint.h>

namespace MicroPrimitive
{
	namespace Checksum
	{
		// Fletcher checksum: two modular sums detect accidental data corruption.
		// Supports streaming, reusable state and non-destructive digests; not a secure MAC.
		namespace Fletcher
		{
			// The 16-bit result sums bytes; the 32-bit result sums little-endian words.
			// 8-bit accumulators modulo 255, packed as sum2:sum1.
			class Calculator16
			{
			private:
				uint8_t Sum1{};
				uint8_t Sum2{};

			public:
				using SavedState = Calculator16;

				constexpr Calculator16() = default;

				SavedState GetState() const
				{
					return *this;
				}

				void SetState(const SavedState& state)
				{
					*this = state;
				}

				void Reset(const uint8_t sum1 = 0, const uint8_t sum2 = 0)
				{
					Sum1 = sum1 == UINT8_MAX ? 0 : sum1;
					Sum2 = sum2 == UINT8_MAX ? 0 : sum2;
				}

				void Update(const void* data, const size_t length)
				{
					auto input = static_cast<const uint8_t*>(data);
					size_t remaining = length;
					while (remaining != 0)
					{
						uint16_t sum = static_cast<uint16_t>(Sum1) + *input++;
						if (sum >= UINT8_MAX) sum -= UINT8_MAX;
						Sum1 = static_cast<uint8_t>(sum);
						sum += Sum2;
						if (sum >= UINT8_MAX) sum -= UINT8_MAX;
						Sum2 = static_cast<uint8_t>(sum);
						--remaining;
					}
				}

				uint16_t Digest() const
				{
					return static_cast<uint16_t>((static_cast<uint16_t>(Sum2) << CHAR_BIT) | Sum1);
				}

				static uint16_t Checksum(const void* data, const size_t length)
				{
					Calculator16 checksum;
					checksum.Update(data, length);
					return checksum.Digest();
				}
			};

			// 16-bit accumulators modulo 65535; a final odd byte is zero-padded at digest.
			class Calculator32
			{
			private:
				uint16_t Sum1{};
				uint16_t Sum2{};
				uint8_t Pending{};
				bool HasPending{};

			public:
				using SavedState = Calculator32;

				constexpr Calculator32() = default;

				SavedState GetState() const
				{
					return *this;
				}

				void SetState(const SavedState& state)
				{
					*this = state;
				}

				void Reset(const uint16_t sum1 = 0, const uint16_t sum2 = 0)
				{
					Sum1 = sum1 == UINT16_MAX ? 0 : sum1;
					Sum2 = sum2 == UINT16_MAX ? 0 : sum2;
					Pending = 0;
					HasPending = false;
				}

				void Update(const void* data, const size_t length)
				{
					auto input = static_cast<const uint8_t*>(data);
					size_t remaining = length;
					if (HasPending && remaining != 0)
					{
						AddWord(static_cast<uint16_t>(Pending | (static_cast<uint16_t>(*input++) << CHAR_BIT)));
						HasPending = false;
						--remaining;
					}
					while (remaining >= sizeof(uint16_t))
					{
						const uint16_t word = static_cast<uint16_t>(input[0] | (static_cast<uint16_t>(input[1]) << CHAR_BIT));
						AddWord(word);
						input += sizeof(uint16_t);
						remaining -= sizeof(uint16_t);
					}
					if (remaining != 0)
					{
						Pending = *input;
						HasPending = true;
					}
				}

				uint32_t Digest() const
				{
					// An odd trailing byte is padded only in the snapshot, never at an Update boundary.
					auto snapshot = *this;
					if (HasPending) snapshot.AddWord(Pending);
					return (static_cast<uint32_t>(snapshot.Sum2) << (sizeof(uint16_t) * CHAR_BIT)) | snapshot.Sum1;
				}

				static uint32_t Checksum(const void* data, const size_t length)
				{
					Calculator32 checksum;
					checksum.Update(data, length);
					return checksum.Digest();
				}

			private:
				void AddWord(const uint16_t word)
				{
					uint32_t sum = static_cast<uint32_t>(Sum1) + word;
					if (sum >= UINT16_MAX) sum -= UINT16_MAX;
					Sum1 = static_cast<uint16_t>(sum);
					sum += Sum2;
					if (sum >= UINT16_MAX) sum -= UINT16_MAX;
					Sum2 = static_cast<uint16_t>(sum);
				}
			};
		}
	}
}

#endif
