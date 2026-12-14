#ifndef _MICRO_PRIMITIVE_ENCODING_COBS_STREAM_DECODER_h
#define _MICRO_PRIMITIVE_ENCODING_COBS_STREAM_DECODER_h

#include "Cobs.h"

namespace MicroPrimitive
{
	namespace Encoding
	{
		namespace Cobs
		{
			class StreamDecoder
			{
			public:
				StreamDecoder(void* output, const size_t capacity) :
					Output(static_cast<uint8_t*>(output)), Capacity(capacity)
				{
					Reset();
				}

				void Reset()
				{
					Length = 0;
					Remaining = 0;
					HasCode = false;
					PendingZero = false;
					Status = Output == nullptr && Capacity != 0 ?
						StreamStatusEnum::InvalidArgument : StreamStatusEnum::InProgress;
				}

				StreamStatusEnum Feed(const uint8_t byte)
				{
					if (Status == StreamStatusEnum::FrameReady) return StreamStatusEnum::FramePending;
					if (Status != StreamStatusEnum::InProgress) return Status;
					if (byte == 0)
					{
						Status = !HasCode || Remaining != 0 ?
							StreamStatusEnum::InvalidEncoding : StreamStatusEnum::FrameReady;
						return Status;
					}
					if (Remaining != 0)
					{
						if (Length == Capacity) return Status = StreamStatusEnum::OutputTooSmall;
						Output[Length++] = byte;
						--Remaining;
					}
					else
					{
						if (PendingZero)
						{
							if (Length == Capacity) return Status = StreamStatusEnum::OutputTooSmall;
							Output[Length++] = 0;
						}
						HasCode = true;
						Remaining = static_cast<uint8_t>(byte - 1);
						PendingZero = byte != UINT8_MAX;
					}
					return StreamStatusEnum::InProgress;
				}

				Result GetFrame() const
				{
					return Status == StreamStatusEnum::FrameReady ?
						Result{ StatusEnum::Ok, Length } : Result{ StatusEnum::InvalidArgument, 0 };
				}

			private:
				uint8_t* Output;
				size_t Capacity;
				size_t Length;
				uint8_t Remaining;
				bool HasCode;
				bool PendingZero;
				StreamStatusEnum Status;
			};
		}
	}
}

#endif
