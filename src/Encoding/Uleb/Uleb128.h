#ifndef _MICRO_PRIMITIVE_ENCODING_ULEB128_h
#define _MICRO_PRIMITIVE_ENCODING_ULEB128_h

#include <stddef.h>
#include <stdint.h>

namespace MicroPrimitive
{
	namespace Encoding
	{
		namespace Uleb128
		{
			enum class StatusEnum : uint8_t
			{
				Ok,
				InvalidArgument,
				OutputTooSmall,
				Truncated,
				Overflow
			};

			template<typename T>
			struct Result
			{
				StatusEnum Code;
				size_t Length;
				T Value;

				constexpr bool IsSuccess() const { return Code == StatusEnum::Ok; }
			};
		}
	}
}

#endif
