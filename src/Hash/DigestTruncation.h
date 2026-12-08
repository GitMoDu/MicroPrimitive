#ifndef _MICRO_PRIMITIVE_HASH_DIGEST_TRUNCATION_h
#define _MICRO_PRIMITIVE_HASH_DIGEST_TRUNCATION_h

#include <stdint.h>

namespace MicroPrimitive
{
	namespace Hash
	{
		namespace Detail
		{
			template <typename T> struct IsDigestInteger { static constexpr bool Value = false; };
			template <> struct IsDigestInteger<uint8_t> { static constexpr bool Value = true; };
			template <> struct IsDigestInteger<uint16_t> { static constexpr bool Value = true; };
			template <> struct IsDigestInteger<uint32_t> { static constexpr bool Value = true; };
			template <> struct IsDigestInteger<uint64_t> { static constexpr bool Value = true; };

			template <typename Result, typename Source> Result TruncateDigest(const Source value)
			{
				static_assert(IsDigestInteger<Result>::Value, "Result must be uint8_t, uint16_t, uint32_t or uint64_t");
				static_assert(sizeof(Result) <= sizeof(Source), "Result cannot be wider than the digest");
				return static_cast<Result>(value);
			}
		}
	}
}

#endif
