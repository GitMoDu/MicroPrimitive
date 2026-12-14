#ifndef _MICRO_PRIMITIVE_ENCODING_COBS_h
#define _MICRO_PRIMITIVE_ENCODING_COBS_h

#include <stddef.h>
#include <stdint.h>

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

			enum class StreamStatusEnum : uint8_t
			{
				InProgress,
				FrameReady,
				FramePending,
				InvalidArgument,
				InvalidEncoding,
				OutputTooSmall
			};

		}
	}
}

#endif
