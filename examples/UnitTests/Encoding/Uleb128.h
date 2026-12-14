#ifndef MICRO_PRIMITIVE_TEST_ULEB128_H
#define MICRO_PRIMITIVE_TEST_ULEB128_H

namespace UnsignedVarintUnitTest
{
	using Varint = MicroPrimitive::Encoding::Uleb128::Codec<uint32_t>;
	using VarintStatus = MicroPrimitive::Encoding::Uleb128::StatusEnum;
	const uint16_t Iterations = 256;
	uint8_t Encoded[10];
	uint32_t VarintValue;
	size_t VarintLength;
	volatile uint32_t ResultSink;

	bool Fail(const __FlashStringHelper* operation, size_t length)
	{
		Serial.print(F("FAIL Encoding "));
		Serial.print(operation);
		Serial.print(F(" length="));
		Serial.println(length);
		return false;
	}

	template<typename T>
	bool TestVarintWidth()
	{
		using Codec = MicroPrimitive::Encoding::Uleb128::Codec<T>;
		const T maximum = static_cast<T>(~static_cast<T>(0));
		const MicroPrimitive::Encoding::Uleb128::Result<T> result = Codec::Encode(maximum, Encoded, sizeof(Encoded));
		if (!result.IsSuccess() || result.Length != Codec::MaxEncodedSize) return Fail(F("ULEB128 width encode"), sizeof(T));
		const auto decoded = Codec::Decode(Encoded, result.Length);
		if (!decoded.IsSuccess() || decoded.Value != maximum || decoded.Length != result.Length)
		{
			return Fail(F("ULEB128 width decode"), sizeof(T));
		}
		Encoded[result.Length - 1] = static_cast<uint8_t>(Encoded[result.Length - 1] + 1);
		if (Codec::Decode(Encoded, result.Length).Code != VarintStatus::Overflow)
		{
			return Fail(F("ULEB128 width overflow"), sizeof(T));
		}
		return true;
	}

	bool Test()
	{
		if (!TestVarintWidth<uint8_t>() || !TestVarintWidth<uint16_t>() ||
			!TestVarintWidth<uint32_t>() || !TestVarintWidth<uint64_t>()) return false;
		const uint32_t values[] = { 0, 127, 128, 624485, UINT32_MAX };
		const uint8_t expected[][5] = { { 0 }, { 0x7f }, { 0x80, 1 }, { 0xe5, 0x8e, 0x26 }, { 0xff, 0xff, 0xff, 0xff, 0x0f } };
		const uint8_t sizes[] = { 1, 1, 2, 3, 5 };
		for (size_t i = 0; i < sizeof(sizes); ++i)
		{
			const auto result = Varint::Encode(values[i], Encoded, sizeof(Encoded));
			if (!result.IsSuccess() || result.Length != sizes[i] || memcmp(Encoded, expected[i], sizes[i]) != 0)
			{
				return Fail(F("ULEB128 encode vector"), i);
			}
			const auto restored = Varint::Decode(Encoded, result.Length);
			if (!restored.IsSuccess() || restored.Value != values[i] || restored.Length != sizes[i])
			{
				return Fail(F("ULEB128 decode vector"), i);
			}
		}
		const uint8_t truncated[] = { 0x80 };
		const uint8_t overflow[] = { 0xff, 0xff, 0xff, 0xff, 0x10 };
		if (Varint::Decode(truncated, sizeof(truncated)).Code != VarintStatus::Truncated ||
			Varint::Decode(overflow, sizeof(overflow)).Code != VarintStatus::Overflow ||
			Varint::Encode(128, Encoded, 1).Code != VarintStatus::OutputTooSmall)
		{
			return Fail(F("ULEB128 errors"), 0);
		}
		Serial.println(F("PASS uleb128"));
		return true;
	}

	ENCODING_NOINLINE Varint::Result VarintEncode()
	{
		return Varint::Encode(VarintValue, Encoded, sizeof(Encoded));
	}

	ENCODING_NOINLINE Varint::Result VarintDecode()
	{
		return Varint::Decode(Encoded, VarintLength);
	}

	bool BenchmarkOperation(bool encode)
	{
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			ENCODING_BARRIER();
			const auto result = encode ? VarintEncode() : VarintDecode();
			if (!result.IsSuccess() || result.Length != VarintLength || result.Value != VarintValue)
			{
				return Fail(F("ULEB128 benchmark"), VarintLength);
			}
			sum += encode ? static_cast<uint32_t>(result.Length) : result.Value;
		}
		ENCODING_BARRIER();
		const uint32_t elapsed = micros() - start;
		ResultSink = sum;
		Serial.print(encode ? F("uleb128_u32_encode") : F("uleb128_u32_decode"));
		Serial.print(',');
		Serial.print(VarintLength);
		Serial.print(',');
		Serial.print(Iterations);
		Serial.print(',');
		Serial.print(elapsed);
		Serial.print(',');
		Serial.println(ResultSink, HEX);
		return true;
	}

	bool Benchmark()
	{
		const uint32_t values[] = { 0, 128, 16384, 2097152, UINT32_MAX };
		for (uint32_t value : values)
		{
			VarintValue = value;
			const auto prepared = VarintEncode();
			if (!prepared.IsSuccess())
			{
				Fail(F("ULEB128 preparation"), 0);
				return false;
			}
			VarintLength = prepared.Length;
			if (!BenchmarkOperation(true) || !BenchmarkOperation(false)) return false;
		}
		return true;
	}
}

#endif
