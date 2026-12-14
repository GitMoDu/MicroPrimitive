#ifndef MICRO_PRIMITIVE_TEST_SLEB128_H
#define MICRO_PRIMITIVE_TEST_SLEB128_H

namespace SignedVarintUnitTest
{
	using Codec = MicroPrimitive::Encoding::Sleb128::Codec<int32_t>;
	using Status = MicroPrimitive::Encoding::Sleb128::StatusEnum;
	uint8_t Encoded[10];
	int32_t Value;
	size_t Length;
	volatile uint32_t ResultSink;

	bool Fail(const __FlashStringHelper* operation, size_t index)
	{
		Serial.print(F("FAIL SLEB128 "));
		Serial.print(operation);
		Serial.print(F(" index="));
		Serial.println(index);
		return false;
	}

	template<typename T>
	bool TestWidth(T minimum, T maximum)
	{
		using WidthCodec = MicroPrimitive::Encoding::Sleb128::Codec<T>;
		const T values[] = { minimum, static_cast<T>(minimum + 1), static_cast<T>(-65),
			static_cast<T>(-64), static_cast<T>(-1), 0, 63, 64, static_cast<T>(maximum - 1), maximum };
		for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
		{
			const MicroPrimitive::Encoding::Sleb128::Result<T> encoded = WidthCodec::Encode(values[i], Encoded, sizeof(Encoded));
			if (!encoded.IsSuccess() || encoded.Length != WidthCodec::GetEncodedSize(values[i]) ||
				encoded.Value != values[i] || encoded.Length > WidthCodec::MaxEncodedSize) return Fail(F("width encode"), i);
			const auto decoded = WidthCodec::Decode(Encoded, encoded.Length);
			if (!decoded.IsSuccess() || decoded.Value != values[i] || decoded.Length != encoded.Length)
				return Fail(F("width decode"), i);
		}
		const auto maximumEncoded = WidthCodec::Encode(maximum, Encoded, sizeof(Encoded));
		if (maximumEncoded.Length != WidthCodec::MaxEncodedSize) return Fail(F("maximum size"), sizeof(T));
		Encoded[maximumEncoded.Length - 1] |= 0x40;
		if (WidthCodec::Decode(Encoded, maximumEncoded.Length).Code != Status::Overflow)
			return Fail(F("positive overflow"), sizeof(T));
		const auto minimumEncoded = WidthCodec::Encode(minimum, Encoded, sizeof(Encoded));
		if (minimumEncoded.Length != WidthCodec::MaxEncodedSize) return Fail(F("minimum size"), sizeof(T));
		Encoded[minimumEncoded.Length - 1] &= 0x3f;
		if (WidthCodec::Decode(Encoded, minimumEncoded.Length).Code != Status::Overflow)
			return Fail(F("negative overflow"), sizeof(T));
		WidthCodec::Encode(maximum, Encoded, sizeof(Encoded));
		Encoded[WidthCodec::MaxEncodedSize - 1] |= 0x80;
		if (WidthCodec::Decode(Encoded, WidthCodec::MaxEncodedSize).Code != Status::Overflow)
			return Fail(F("unterminated maximum"), sizeof(T));
		for (size_t i = 0; i < WidthCodec::MaxEncodedSize; ++i) Encoded[i] = 0x80;
		Encoded[WidthCodec::MaxEncodedSize - 1] = 0;
		const auto zero = WidthCodec::Decode(Encoded, WidthCodec::MaxEncodedSize);
		if (!zero.IsSuccess() || zero.Value != 0 || zero.Length != WidthCodec::MaxEncodedSize)
			return Fail(F("full width positive extension"), sizeof(T));
		for (size_t i = 0; i < WidthCodec::MaxEncodedSize; ++i) Encoded[i] = 0xff;
		Encoded[WidthCodec::MaxEncodedSize - 1] = 0x7f;
		const auto minusOne = WidthCodec::Decode(Encoded, WidthCodec::MaxEncodedSize);
		if (!minusOne.IsSuccess() || minusOne.Value != -1 || minusOne.Length != WidthCodec::MaxEncodedSize)
			return Fail(F("full width negative extension"), sizeof(T));
		return true;
	}

	bool Test()
	{
		if (!TestWidth<int8_t>(INT8_MIN, INT8_MAX) || !TestWidth<int16_t>(INT16_MIN, INT16_MAX) ||
			!TestWidth<int32_t>(INT32_MIN, INT32_MAX) || !TestWidth<int64_t>(INT64_MIN, INT64_MAX)) return false;
		const int32_t values[] = { 0, -1, 63, 64, -64, -65, 624485, -624485, INT32_MAX, INT32_MIN };
		const uint8_t expected[][5] = { { 0 }, { 0x7f }, { 0x3f }, { 0xc0, 0 }, { 0x40 }, { 0xbf, 0x7f },
			{ 0xe5, 0x8e, 0x26 }, { 0x9b, 0xf1, 0x59 }, { 0xff, 0xff, 0xff, 0xff, 0x07 },
			{ 0x80, 0x80, 0x80, 0x80, 0x78 } };
		const uint8_t sizes[] = { 1, 1, 1, 2, 1, 2, 3, 3, 5, 5 };
		for (size_t i = 0; i < sizeof(sizes); ++i)
		{
			const auto encoded = Codec::Encode(values[i], Encoded, sizeof(Encoded));
			if (!encoded.IsSuccess() || encoded.Length != sizes[i] || memcmp(Encoded, expected[i], sizes[i]) != 0)
				return Fail(F("encode vector"), i);
			const auto decoded = Codec::Decode(expected[i], sizes[i]);
			if (!decoded.IsSuccess() || decoded.Length != sizes[i] || decoded.Value != values[i])
				return Fail(F("decode vector"), i);
		}
		using WideCodec = MicroPrimitive::Encoding::Sleb128::Codec<int64_t>;
		const uint8_t wideExpected[][10] = {
			{ 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00 },
			{ 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x7f }
		};
		const int64_t wideValues[] = { INT64_MAX, INT64_MIN };
		for (size_t i = 0; i < 2; ++i)
		{
			const auto encoded = WideCodec::Encode(wideValues[i], Encoded, sizeof(Encoded));
			const auto decoded = WideCodec::Decode(wideExpected[i], sizeof(wideExpected[i]));
			if (!encoded.IsSuccess() || encoded.Length != sizeof(wideExpected[i]) ||
				memcmp(Encoded, wideExpected[i], sizeof(wideExpected[i])) != 0 ||
				!decoded.IsSuccess() || decoded.Length != sizeof(wideExpected[i]) || decoded.Value != wideValues[i])
				return Fail(F("64-bit vector"), i);
		}
		for (int16_t i = INT8_MIN; i <= INT8_MAX; ++i)
		{
			using SmallCodec = MicroPrimitive::Encoding::Sleb128::Codec<int8_t>;
			const auto encoded = SmallCodec::Encode(static_cast<int8_t>(i), Encoded, sizeof(Encoded));
			const auto decoded = SmallCodec::Decode(Encoded, encoded.Length);
			if (!encoded.IsSuccess() || !decoded.IsSuccess() || decoded.Value != i) return Fail(F("int8 round trip"), i - INT8_MIN);
		}
		const uint8_t positiveExtension[] = { 0x80, 0x00, 0x55 };
		const uint8_t negativeExtension[] = { 0xff, 0x7f, 0x55 };
		const auto positive = Codec::Decode(positiveExtension, sizeof(positiveExtension));
		const auto negative = Codec::Decode(negativeExtension, sizeof(negativeExtension));
		if (!positive.IsSuccess() || positive.Value != 0 || positive.Length != 2 ||
			!negative.IsSuccess() || negative.Value != -1 || negative.Length != 2) return Fail(F("sign extension"), 0);
		const uint8_t truncated[] = { 0x80 };
		Encoded[0] = 0xa5;
		const auto small = Codec::Encode(64, Encoded, 1);
		if (small.Code != Status::OutputTooSmall || small.Length != 0 || small.Value != 0 || Encoded[0] != 0xa5 ||
			Codec::Encode(0, nullptr, 0).Code != Status::OutputTooSmall ||
			Codec::Encode(0, nullptr, 1).Code != Status::InvalidArgument ||
			Codec::Decode(nullptr, 1).Code != Status::InvalidArgument ||
			Codec::Decode(nullptr, 0).Code != Status::Truncated ||
			Codec::Decode(truncated, sizeof(truncated)).Code != Status::Truncated) return Fail(F("errors"), 0);
		Serial.println(F("PASS sleb128"));
		return true;
	}

	ENCODING_NOINLINE Codec::Result Encode()
	{
		return Codec::Encode(Value, Encoded, sizeof(Encoded));
	}

	ENCODING_NOINLINE Codec::Result Decode()
	{
		return Codec::Decode(Encoded, Length);
	}

	bool BenchmarkOperation(bool encode)
	{
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < 256; ++i)
		{
			ENCODING_BARRIER();
			const auto result = encode ? Encode() : Decode();
			if (!result.IsSuccess() || result.Length != Length || result.Value != Value) return Fail(F("benchmark"), Length);
			sum += encode ? static_cast<uint32_t>(result.Length) : static_cast<uint32_t>(result.Value);
		}
		ENCODING_BARRIER();
		const uint32_t elapsed = micros() - start;
		ResultSink = sum;
		Serial.print(encode ? F("sleb128_i32_encode") : F("sleb128_i32_decode"));
		Serial.print(',');
		Serial.print(Length);
		Serial.print(',');
		Serial.print(256);
		Serial.print(',');
		Serial.print(elapsed);
		Serial.print(',');
		Serial.println(ResultSink, HEX);
		return true;
	}

	bool Benchmark()
	{
		const int32_t values[] = { -1, -65, -8193, -1048577, INT32_MIN };
		for (int32_t value : values)
		{
			Value = value;
			const auto prepared = Encode();
			if (!prepared.IsSuccess()) return Fail(F("benchmark preparation"), 0);
			Length = prepared.Length;
			if (!BenchmarkOperation(true) || !BenchmarkOperation(false)) return false;
		}
		return true;
	}
}

#endif
