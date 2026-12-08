#include <Arduino.h>
#include <MicroPrimitive.h>
#include <string.h>

namespace ManchesterUnitTest
{
	template<bool ReversePolarity = false>
	using Manchester = MicroPrimitive::LineCoding::Manchester::Codec<ReversePolarity>;
	using ManchesterStatus = MicroPrimitive::LineCoding::Manchester::StatusEnum;

	bool Fail(const __FlashStringHelper* operation, size_t value)
	{
		Serial.print(F("FAIL Manchester "));
		Serial.print(operation);
		Serial.print(F(" value="));
		Serial.println(value);
		return false;
	}

	template<bool ReversePolarity>
	bool TestPolarity()
	{
		for (uint16_t value = 0; value < 256; ++value)
		{
			const uint8_t input = static_cast<uint8_t>(value);
			uint8_t encoded[2];
			uint8_t decoded = 0;
			const auto result = Manchester<ReversePolarity>::Encode(&input, 1, encoded, sizeof(encoded));
			const auto restored = Manchester<ReversePolarity>::Decode(encoded, sizeof(encoded), &decoded, 1);
			if (!result.IsSuccess() || result.Length != sizeof(encoded) || !restored.IsSuccess() ||
				restored.Length != 1 || decoded != input)
			{
				return Fail(F("byte round trip"), value);
			}
		}
		return true;
	}

	bool Test()
	{
		if (!TestPolarity<false>() || !TestPolarity<true>()) return false;
		const uint8_t input[] = { 0x80, 0x01, 0x5a };
		uint8_t encoded[sizeof(input) * 2];
		const auto result = Manchester<>::Encode(input, sizeof(input), encoded, sizeof(encoded));
		if (!result.IsSuccess() || result.Length != sizeof(encoded)) return Fail(F("size"), sizeof(input));
		if (encoded[0] != 0x95 || encoded[1] != 0x55) return Fail(F("MSB-first vector"), 0);

		uint8_t output[sizeof(input)];
		memset(output, 0xa5, sizeof(output));
		const auto shortOutput = Manchester<>::Decode(encoded, sizeof(encoded), output, sizeof(output) - 1);
		if (shortOutput.Code != ManchesterStatus::OutputTooSmall || output[0] != 0xa5)
		{
			return Fail(F("decode capacity"), sizeof(output) - 1);
		}
		const uint8_t malformed[] = { 0x00, 0x66 };
		const auto invalid = Manchester<>::Decode(malformed, sizeof(malformed), output, sizeof(output));
		if (invalid.Code != ManchesterStatus::InvalidEncoding) return Fail(F("invalid symbol"), 0);
		const auto odd = Manchester<>::Decode(malformed, 1, output, sizeof(output));
		if (odd.Code != ManchesterStatus::InvalidEncoding) return Fail(F("odd encoded size"), 1);
		Serial.println(F("PASS Manchester"));
		return true;
	}
}

#if defined(__GNUC__)
#define LINE_CODING_NOINLINE __attribute__((noinline))
#define LINE_CODING_BARRIER() asm volatile("" ::: "memory")
#elif defined(_MSC_VER)
#include <intrin.h>
#define LINE_CODING_NOINLINE __declspec(noinline)
#define LINE_CODING_BARRIER() _ReadWriteBarrier()
#else
#error This benchmark requires a supported compiler memory barrier.
#endif

#include "EightBTenB.h"

namespace LineCodingUnitTest
{
	struct FourBFiveB : MicroPrimitive::LineCoding::FourBFiveB::Codec<>
	{
		using StatusEnum = MicroPrimitive::LineCoding::FourBFiveB::StatusEnum;
	};
	template<bool ReversePolarity = false>
	using Manchester = MicroPrimitive::LineCoding::Manchester::Codec<ReversePolarity>;

	uint8_t Bytes[128];
	uint8_t Encoded[256];
	uint8_t Decoded[128];
	size_t EncodedLength;
	volatile uint32_t ResultSink;
	const uint16_t Iterations = 256;

	bool Fail(const __FlashStringHelper* operation, size_t length)
	{
		Serial.print(F("FAIL LineCoding "));
		Serial.print(operation);
		Serial.print(F(" length="));
		Serial.println(length);
		return false;
	}

	bool TestFourBFiveB()
	{
		const uint8_t input[] = { 0x12, 0x34 };
		const uint8_t expected[] = { 0x4d, 0x2a, 0xa0 };
		const auto vector = FourBFiveB::Encode(input, sizeof(input), Encoded, sizeof(Encoded));
		if (!vector.IsSuccess() || vector.Length != sizeof(expected) || memcmp(Encoded, expected, sizeof(expected)) != 0)
		{
			return Fail(F("4B/5B vector"), sizeof(input));
		}
		for (uint16_t value = 0; value < 256; ++value)
		{
			const uint8_t byte = static_cast<uint8_t>(value);
			const auto result = FourBFiveB::Encode(&byte, 1, Encoded, sizeof(Encoded));
			const auto restored = FourBFiveB::Decode(Encoded, result.Length, Decoded, sizeof(Decoded));
			if (!result.IsSuccess() || result.Length != 2 || !restored.IsSuccess() ||
				restored.Length != 1 || Decoded[0] != byte) return Fail(F("4B/5B single byte"), value);
		}
		for (size_t length = 0; length <= sizeof(Bytes); ++length)
		{
			for (size_t i = 0; i < length; ++i) Bytes[i] = static_cast<uint8_t>(i * 37 + length);
			const auto result = FourBFiveB::Encode(Bytes, length, Encoded, sizeof(Encoded));
			const auto restored = FourBFiveB::Decode(Encoded, result.Length, Decoded, length);
			if (!result.IsSuccess() || !restored.IsSuccess() || restored.Length != length ||
				memcmp(Bytes, Decoded, length) != 0) return Fail(F("4B/5B round trip"), length);
		}
		const uint8_t invalid[] = { 0, 0 };
		const uint8_t padding[] = { 0xf7, 0x81 };
		if (FourBFiveB::Decode(invalid, 2, Decoded, sizeof(Decoded)).Code != FourBFiveB::StatusEnum::InvalidEncoding ||
			FourBFiveB::Decode(padding, 2, Decoded, sizeof(Decoded)).Code != FourBFiveB::StatusEnum::InvalidEncoding ||
			FourBFiveB::Decode(expected, 1, Decoded, sizeof(Decoded)).Code != FourBFiveB::StatusEnum::InvalidEncoding)
		{
			return Fail(F("4B/5B malformed"), 0);
		}
		if (FourBFiveB::Encode(input, 2, Encoded, 2).Code != FourBFiveB::StatusEnum::OutputTooSmall ||
			FourBFiveB::Decode(expected, 3, Decoded, 1).Code != FourBFiveB::StatusEnum::OutputTooSmall ||
			!FourBFiveB::Encode(nullptr, 0, nullptr, 0).IsSuccess() ||
			!FourBFiveB::Decode(nullptr, 0, nullptr, 0).IsSuccess() ||
			FourBFiveB::GetEncodedBufferSize(static_cast<size_t>(-1)).Code != FourBFiveB::StatusEnum::SizeOverflow)
		{
			return Fail(F("4B/5B capacity/empty/overflow"), 0);
		}
		Serial.println(F("PASS 4B/5B"));
		return true;
	}

	template<typename Codec, bool Encode>
	LINE_CODING_NOINLINE auto Operate(size_t length) -> decltype(Codec::Encode(Bytes, length, Encoded, sizeof(Encoded)))
	{
		if (Encode) return Codec::Encode(Bytes, length, Encoded, sizeof(Encoded));
		return Codec::Decode(Encoded, EncodedLength, Decoded, sizeof(Decoded));
	}

	template<typename Codec, bool Encode>
	bool Benchmark(const __FlashStringHelper* name, size_t length)
	{
		const size_t expected = Encode ? Codec::GetEncodedBufferSize(length).Length : length;
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			LINE_CODING_BARRIER();
			const auto result = Operate<Codec, Encode>(length);
			if (!result.IsSuccess() || result.Length != expected) return Fail(name, length);
			sum += static_cast<uint32_t>(result.Length);
		}
		LINE_CODING_BARRIER();
		const uint32_t elapsed = micros() - start;
		if (!Encode && memcmp(Bytes, Decoded, length) != 0) return Fail(name, length);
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

	template<typename Codec>
	bool RunLength(const __FlashStringHelper* encode, const __FlashStringHelper* decode, size_t length)
	{
		if (!Benchmark<Codec, true>(encode, length)) return false;
		EncodedLength = Codec::GetEncodedBufferSize(length).Length;
		return Benchmark<Codec, false>(decode, length);
	}

	void Run()
	{
		Serial.println(F("MicroPrimitive LineCoding: unit tests and benchmark"));
		if (!ManchesterUnitTest::Test() || !TestFourBFiveB() || !EightBTenBUnitTest::Test())
		{
			Serial.println(F("FAIL self-test; benchmark aborted"));
			return;
		}
		Serial.println(F("PASS self-test"));
		for (size_t i = 0; i < sizeof(Bytes); ++i) Bytes[i] = static_cast<uint8_t>(i * 37 + 11);
		Serial.println(F("algorithm,bytes,iterations,total_us,result_sum_hex"));
		const size_t lengths[] = { 8, 16, 64, 128 };
		for (size_t length : lengths)
		{
			if (!RunLength<Manchester<>>(F("manchester_encode"), F("manchester_decode"), length) ||
				!RunLength<FourBFiveB>(F("four_b_five_b_encode"), F("four_b_five_b_decode"), length)) return;
		}
		if (!EightBTenBUnitTest::Benchmark()) return;
		Serial.println(F("DONE"));
	}
}

void setup()
{
	Serial.begin(115200);
	delay(2000);
	LineCodingUnitTest::Run();
}

void loop()
{
}
