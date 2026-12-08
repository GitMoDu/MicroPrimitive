#include <Arduino.h>
#include <MicroPrimitive.h>
#include <string.h>

#if defined(__GNUC__)
#define ENCODING_NOINLINE __attribute__((noinline))
#define ENCODING_BARRIER() asm volatile("" ::: "memory")
#elif defined(_MSC_VER)
#include <intrin.h>
#define ENCODING_NOINLINE __declspec(noinline)
#define ENCODING_BARRIER() _ReadWriteBarrier()
#else
#error This benchmark requires a supported compiler memory barrier.
#endif

#include "Uleb128.h"
#include "Sleb128.h"

namespace EncodingUnitTest
{
	struct Cobs : MicroPrimitive::Encoding::Cobs::Codec
	{
		using Result = MicroPrimitive::Encoding::Cobs::Result;
		using StatusEnum = MicroPrimitive::Encoding::Cobs::StatusEnum;
	};

	const uint16_t Iterations = 256;
	uint8_t Bytes[255];
	uint8_t Encoded[258];
	uint8_t Decoded[255];
	size_t EncodedLength;
	volatile uint32_t ResultSink;

	bool Fail(const __FlashStringHelper* operation, size_t length)
	{
		Serial.print(F("FAIL Encoding "));
		Serial.print(operation);
		Serial.print(F(" length="));
		Serial.println(length);
		return false;
	}

	bool Test()
	{
		const uint8_t sample[] = { 0x11, 0, 0x22, 0 };
		const uint8_t expected[] = { 2, 0x11, 2, 0x22, 1 };
		const auto vector = Cobs::Encode(sample, sizeof(sample), Encoded, sizeof(Encoded));
		if (!vector.IsSuccess() || vector.Length != sizeof(expected) ||
			memcmp(Encoded, expected, sizeof(expected)) != 0) return Fail(F("known vector"), sizeof(sample));

		for (uint16_t value = 0; value < 256; ++value)
		{
			Bytes[0] = static_cast<uint8_t>(value);
			const auto result = Cobs::Encode(Bytes, 1, Encoded, sizeof(Encoded));
			const auto restored = Cobs::Decode(Encoded, result.Length, Decoded, sizeof(Decoded));
			if (!result.IsSuccess() || result.Length != 2 || !restored.IsSuccess() ||
				restored.Length != 1 || Decoded[0] != Bytes[0]) return Fail(F("single byte"), value);
		}

		for (uint8_t pattern = 0; pattern < 3; ++pattern)
		{
			for (size_t i = 0; i < sizeof(Bytes); ++i)
			{
				Bytes[i] = pattern == 0 ? 0 : pattern == 1 ? 0x5a : static_cast<uint8_t>(i * 37U + 11U);
			}
			for (size_t length = 0; length <= sizeof(Bytes); ++length)
			{
				const auto result = Cobs::Encode(Bytes, length, Encoded, sizeof(Encoded));
				if (!result.IsSuccess()) return Fail(F("encode"), length);
				for (size_t i = 0; i < result.Length; ++i)
				{
					if (Encoded[i] == 0) return Fail(F("zero in encoding"), length);
				}
				if (pattern == 1 && length == 254 &&
					(result.Length != 256 || Encoded[0] != 255 || Encoded[255] != 1))
				{
					return Fail(F("254-byte boundary"), length);
				}
				const auto restored = Cobs::Decode(Encoded, result.Length, Decoded, length);
				if (!restored.IsSuccess() || restored.Length != length || memcmp(Bytes, Decoded, length) != 0)
				{
					return Fail(F("round trip"), length);
				}
				const auto strict = Cobs::Decode<true>(Encoded, result.Length, Decoded, length);
				if (!strict.IsSuccess() || strict.Length != length || memcmp(Bytes, Decoded, length) != 0)
				{
					return Fail(F("strict round trip"), length);
				}
				const auto inPlace = Cobs::Decode(Encoded, result.Length, Encoded, length);
				if (!inPlace.IsSuccess() || inPlace.Length != length || memcmp(Bytes, Encoded, length) != 0)
				{
					return Fail(F("in-place decode"), length);
				}
			}
		}

		const uint8_t malformed[][3] = { { 0, 0, 0 }, { 3, 0x11, 0 }, { 2, 0, 0 }, { 1, 0, 0 } };
		const uint8_t sizes[] = { 1, 2, 2, 2 };
		for (size_t i = 0; i < sizeof(sizes); ++i)
		{
			memset(Decoded, 0xa5, sizeof(Decoded));
			const auto invalid = Cobs::Decode<true>(malformed[i], sizes[i], Decoded, sizeof(Decoded));
			if (invalid.Code != Cobs::StatusEnum::InvalidEncoding || invalid.Length != 0)
			{
				return Fail(F("malformed status"), i);
			}
			for (uint8_t byte : Decoded)
			{
				if (byte != 0xa5) return Fail(F("malformed wrote output"), i);
			}
		}
		const uint8_t uncheckedPayload[] = { 2, 0 };
		const auto fast = Cobs::Decode(uncheckedPayload, sizeof(uncheckedPayload), Decoded, sizeof(Decoded));
		if (!fast.IsSuccess() || fast.Length != 1 || Decoded[0] != 0)
		{
			return Fail(F("default skips payload validation"), 1);
		}
		const uint8_t lateInvalid[] = { 2, 0x11, 0 };
		memset(Decoded, 0xa5, sizeof(Decoded));
		const auto partial = Cobs::Decode(lateInvalid, sizeof(lateInvalid), Decoded, sizeof(Decoded));
		if (partial.Code != Cobs::StatusEnum::InvalidEncoding || partial.Length != 0 ||
			Decoded[0] != 0x11 || Decoded[1] != 0 || Decoded[2] != 0xa5)
		{
			return Fail(F("default partial output"), 0);
		}
		uint8_t inPlaceInvalid[] = { 2, 0x11, 0 };
		const auto strictInvalid = Cobs::DecodeInPlace<true>(inPlaceInvalid, sizeof(inPlaceInvalid));
		if (strictInvalid.Code != Cobs::StatusEnum::InvalidEncoding || strictInvalid.Length != 0 ||
			memcmp(inPlaceInvalid, lateInvalid, sizeof(lateInvalid)) != 0)
		{
			return Fail(F("strict in-place error"), 0);
		}
		const auto strictPrecedence = Cobs::Decode<true>(lateInvalid, sizeof(lateInvalid), nullptr, 0);
		const auto fastPrecedence = Cobs::Decode(lateInvalid, sizeof(lateInvalid), nullptr, 0);
		if (strictPrecedence.Code != Cobs::StatusEnum::InvalidEncoding ||
			fastPrecedence.Code != Cobs::StatusEnum::OutputTooSmall)
		{
			return Fail(F("decode error precedence"), 0);
		}
		memset(Decoded, 0xa5, sizeof(Decoded));
		memset(Encoded, 0xa5, sizeof(Encoded));
		const auto small = Cobs::Encode(sample, sizeof(sample), Encoded, sizeof(sample));
		if (small.Code != Cobs::StatusEnum::OutputTooSmall || small.Length != 0 || Encoded[0] != 0xa5)
		{
			return Fail(F("encode capacity"), sizeof(sample));
		}
		const auto smallDecode = Cobs::Decode<true>(expected, sizeof(expected), Decoded, sizeof(sample) - 1);
		if (smallDecode.Code != Cobs::StatusEnum::OutputTooSmall || smallDecode.Length != 0 || Decoded[0] != 0xa5)
		{
			return Fail(F("decode capacity"), sizeof(sample));
		}
		const auto empty = Cobs::Encode(nullptr, 0, Encoded, 1);
		const auto emptyDecode = Cobs::Decode(Encoded, empty.Length, nullptr, 0);
		const auto strictEmpty = Cobs::Decode<true>(Encoded, empty.Length, nullptr, 0);
		if (!empty.IsSuccess() || empty.Length != 1 || Encoded[0] != 1 ||
			!emptyDecode.IsSuccess() || emptyDecode.Length != 0 ||
			!strictEmpty.IsSuccess() || strictEmpty.Length != 0) return Fail(F("empty packet"), 0);
		if (Cobs::Decode(nullptr, 0, nullptr, 0).Code != Cobs::StatusEnum::InvalidArgument ||
			Cobs::Decode(Encoded, 0, nullptr, 0).Code != Cobs::StatusEnum::InvalidEncoding ||
			Cobs::Encode(nullptr, 1, Encoded, sizeof(Encoded)).Code != Cobs::StatusEnum::InvalidArgument)
		{
			return Fail(F("invalid arguments"), 0);
		}
		memset(Bytes, 0x5a, sizeof(Bytes));
		const auto fullBlock = Cobs::Encode(Bytes, 254, Encoded, sizeof(Encoded));
		if (!fullBlock.IsSuccess() || fullBlock.Length != 256) return Fail(F("full block encode"), 254);
		const auto terminalBlock = Cobs::Decode<true>(Encoded, fullBlock.Length - 1, Decoded, sizeof(Decoded));
		if (!terminalBlock.IsSuccess() || terminalBlock.Length != 254 || memcmp(Bytes, Decoded, 254) != 0)
		{
			return Fail(F("terminal full block"), 254);
		}
		const auto strictInPlace = Cobs::DecodeInPlace<true>(Encoded, fullBlock.Length);
		if (!strictInPlace.IsSuccess() || strictInPlace.Length != 254 || memcmp(Bytes, Encoded, 254) != 0)
		{
			return Fail(F("strict in-place decode"), 254);
		}
		if (Cobs::GetEncodedBufferSize(static_cast<size_t>(-1)).Code != Cobs::StatusEnum::SizeOverflow)
		{
			return Fail(F("size overflow"), 0);
		}
		Serial.println(F("PASS cobs"));
		return true;
	}

	ENCODING_NOINLINE Cobs::Result Encode(size_t length)
	{
		return Cobs::Encode(Bytes, length, Encoded, sizeof(Encoded));
	}

	ENCODING_NOINLINE Cobs::Result Decode(size_t)
	{
		return Cobs::Decode(Encoded, EncodedLength, Decoded, sizeof(Decoded));
	}

	bool Benchmark(const __FlashStringHelper* name, size_t length, Cobs::Result (*operation)(size_t))
	{
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			ENCODING_BARRIER();
			const auto result = operation(length);
			if (!result.IsSuccess()) return Fail(F("benchmark operation"), length);
			sum += static_cast<uint32_t>(result.Length);
		}
		const uint32_t elapsed = micros() - start;
		ResultSink = sum;
		Serial.print(name);
		Serial.print(',');
		Serial.print(length);
		Serial.print(',');
		Serial.print(Iterations);
		Serial.print(',');
		Serial.print(elapsed);
		Serial.print(',');
		Serial.println(ResultSink, HEX);
		return true;
	}

	void Run()
	{
		Serial.println(F("MicroPrimitive Encoding: unit tests and benchmark"));
		if (!Test() || !UnsignedVarintUnitTest::Test() || !SignedVarintUnitTest::Test())
		{
			Serial.println(F("FAIL self-test; benchmark aborted"));
			return;
		}
		Serial.println(F("PASS self-test"));
		for (size_t i = 0; i < sizeof(Bytes); ++i) Bytes[i] = static_cast<uint8_t>(i * 37U + 11U);
		Serial.println(F("algorithm,bytes,iterations,total_us,result_sum_hex"));
		const size_t lengths[] = { 8, 16, 64, 128 };
		for (size_t length : lengths)
		{
			if (!Benchmark(F("cobs_encode"), length, Encode)) return;
			const auto encoded = Encode(length);
			if (!encoded.IsSuccess())
			{
				Fail(F("decode preparation"), length);
				return;
			}
			EncodedLength = encoded.Length;
			if (!Benchmark(F("cobs_decode"), length, Decode)) return;
		}
		if (!UnsignedVarintUnitTest::Benchmark() || !SignedVarintUnitTest::Benchmark()) return;
		Serial.println(F("DONE"));
	}
}

void setup()
{
	Serial.begin(115200);
	delay(2000);
	EncodingUnitTest::Run();
}

void loop()
{
}
