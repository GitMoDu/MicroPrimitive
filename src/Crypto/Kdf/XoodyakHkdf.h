#ifndef _MICRO_PRIMITIVE_CRYPTO_KDF_XOODYAK_HKDF_h
#define _MICRO_PRIMITIVE_CRYPTO_KDF_XOODYAK_HKDF_h

#include <stddef.h>
#include <stdint.h>
#include "../../Vendor/lwc-finalists/Xoodyak/xoodyak-hkdf.h"

namespace MicroPrimitive
{
	namespace Crypto
	{
		namespace Kdf
		{
			namespace Xoodyak { namespace Hkdf
			{
				enum class StatusEnum : uint8_t { Ok, InvalidArgument, OutputTooLarge };

				class Deriver
				{
				public:
					static constexpr size_t MaxOutputSize = XOODYAK_HKDF_OUTPUT_SIZE * 255U;

					// Output must not overlap key, salt or info. Empty inputs may be null.
					static StatusEnum Derive(const void* key, const size_t keyLength,
						const void* salt, const size_t saltLength, const void* info, const size_t infoLength,
						uint8_t* output, const size_t outputLength)
					{
						if ((key == nullptr && keyLength != 0) || (salt == nullptr && saltLength != 0) ||
							(info == nullptr && infoLength != 0) || (output == nullptr && outputLength != 0))
							return StatusEnum::InvalidArgument;
						if (outputLength > MaxOutputSize) return StatusEnum::OutputTooLarge;
						if (outputLength == 0) return StatusEnum::Ok;
						const uint8_t empty = 0;
						const auto keyBytes = key ? static_cast<const uint8_t*>(key) : &empty;
						const auto saltBytes = salt ? static_cast<const uint8_t*>(salt) : &empty;
						const auto infoBytes = info ? static_cast<const uint8_t*>(info) : &empty;
						return xoodyak_hkdf(output, outputLength, keyBytes, keyLength, saltBytes, saltLength,
							infoBytes, infoLength) == 0 ? StatusEnum::Ok : StatusEnum::OutputTooLarge;
					}
				};
			} }
		}
	}
}
#endif
