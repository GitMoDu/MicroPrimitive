#ifndef MICRO_PRIMITIVE_TEST_EIGHT_B_TEN_B_H
#define MICRO_PRIMITIVE_TEST_EIGHT_B_TEN_B_H

namespace EightBTenBUnitTest
{
	using Codec = MicroPrimitive::LineCoding::EightBTenB::Codec;
	using Disparity = MicroPrimitive::LineCoding::EightBTenB::Disparity;
	using Status = MicroPrimitive::LineCoding::EightBTenB::StatusEnum;
	uint8_t Input[32];
	uint8_t Encoded[40];
	uint8_t Decoded[32];
	volatile uint32_t ResultSink;

	bool Fail(const __FlashStringHelper* operation, size_t value)
	{
		Serial.print(F("FAIL 8B/10B "));
		Serial.print(operation);
		Serial.print(F(" value="));
		Serial.println(value);
		return false;
	}

	bool Test()
	{
		struct Vector { uint8_t value; Disparity initial; uint16_t symbol; Disparity next; };
		const Vector vectors[] = {
			{ 0x00, Disparity::Negative, 0x274, Disparity::Negative },
			{ 0x00, Disparity::Positive, 0x18b, Disparity::Positive },
			{ 0x03, Disparity::Negative, 0x31b, Disparity::Positive },
			{ 0x03, Disparity::Positive, 0x314, Disparity::Negative },
			{ 0x3f, Disparity::Negative, 0x2b9, Disparity::Positive },
			{ 0x3f, Disparity::Positive, 0x149, Disparity::Negative },
			{ 0xf1, Disparity::Negative, 0x237, Disparity::Positive },
			{ 0xeb, Disparity::Positive, 0x348, Disparity::Negative }
		};
		for (size_t i = 0; i < sizeof(vectors) / sizeof(vectors[0]); ++i)
		{
			const auto encoded = Codec::EncodeSymbol(vectors[i].value, vectors[i].initial);
			const auto decoded = Codec::DecodeSymbol(vectors[i].symbol, vectors[i].initial);
			if (!encoded.IsSuccess() || encoded.Value != vectors[i].symbol || encoded.NextDisparity != vectors[i].next ||
				!decoded.IsSuccess() || decoded.Value != vectors[i].value || decoded.NextDisparity != vectors[i].next)
				return Fail(F("known vector"), i);
		}
		for (uint8_t polarity = 0; polarity < 2; ++polarity)
		{
			const Disparity initial = polarity ? Disparity::Positive : Disparity::Negative;
			for (uint16_t value = 0; value < 256; ++value)
			{
				const auto encoded = Codec::EncodeSymbol(static_cast<uint8_t>(value), initial);
				const auto decoded = Codec::DecodeSymbol(encoded.Value, initial);
				if (!encoded.IsSuccess() || !decoded.IsSuccess() || decoded.Value != value ||
					decoded.NextDisparity != encoded.NextDisparity) return Fail(F("symbol round trip"), value);
			}
			uint16_t valid = 0;
			for (uint16_t symbol = 0; symbol < 1024; ++symbol)
				if (Codec::DecodeSymbol(symbol, initial).IsSuccess()) ++valid;
			if (valid != 256) return Fail(F("valid symbol count"), valid);
			for (size_t length = 0; length <= sizeof(Input); ++length)
			{
				for (size_t i = 0; i < length; ++i) Input[i] = static_cast<uint8_t>(i * 37U + length);
				const auto encoded = Codec::Encode(Input, length, Encoded, sizeof(Encoded), initial);
				const auto decoded = Codec::Decode(Encoded, encoded.Length, Decoded, sizeof(Decoded), initial);
				if (!encoded.IsSuccess() || !decoded.IsSuccess() || decoded.Length != length ||
					decoded.NextDisparity != encoded.NextDisparity || memcmp(Input, Decoded, length) != 0)
					return Fail(F("buffer round trip"), length);
			}
		}
		const uint8_t input[] = { 0, 0 };
		const uint8_t expected[] = { 0x9d, 0x27, 0x40 };
		const auto packed = Codec::Encode(input, sizeof(input), Encoded, sizeof(Encoded), Disparity::Negative);
		if (!packed.IsSuccess() || packed.Length != sizeof(expected) || memcmp(Encoded, expected, sizeof(expected)))
			return Fail(F("packed vector"), 0);
		const uint8_t stream[] = { 0x03, 0x3f, 0x44, 0xf1, 0xeb, 0x00, 0x80, 0xff };
		const auto whole = Codec::Encode(stream, sizeof(stream), Encoded, sizeof(Encoded), Disparity::Negative);
		uint8_t chunks[10];
		const auto first = Codec::Encode(stream, 4, chunks, 5, Disparity::Negative);
		const auto second = Codec::Encode(stream + 4, 4, chunks + 5, 5, first.NextDisparity);
		if (!whole.IsSuccess() || !first.IsSuccess() || !second.IsSuccess() ||
			whole.NextDisparity != second.NextDisparity || memcmp(Encoded, chunks, sizeof(chunks)) != 0)
			return Fail(F("chunk continuity"), 0);
		Codec::Encode(input, sizeof(input), Encoded, sizeof(Encoded), Disparity::Negative);
		Encoded[2] |= 1;
		const auto badPadding = Codec::Decode(Encoded, 3, Decoded, sizeof(Decoded), Disparity::Negative);
		if (badPadding.Code != Status::InvalidEncoding || badPadding.Length != 0 || badPadding.NextDisparity != Disparity::Negative ||
			Codec::Decode(Encoded, 1, Decoded, sizeof(Decoded), Disparity::Negative).Code != Status::InvalidEncoding ||
			Codec::DecodeSymbol(0, Disparity::Negative).Code != Status::InvalidEncoding ||
			Codec::DecodeSymbol(0x400, Disparity::Negative).Code != Status::InvalidEncoding ||
			Codec::DecodeSymbol(0x0fa, Disparity::Negative).Code != Status::InvalidEncoding ||
			Codec::DecodeSymbol(0x18b, Disparity::Negative).Code != Status::InvalidEncoding ||
			Codec::Encode(input, 2, Encoded, 2, Disparity::Negative).Code != Status::OutputTooSmall ||
			Codec::Decode(expected, 3, Decoded, 1, Disparity::Negative).Code != Status::OutputTooSmall ||
			Codec::Encode(nullptr, 1, Encoded, sizeof(Encoded), Disparity::Negative).Code != Status::InvalidArgument ||
			Codec::Decode(nullptr, 1, Decoded, sizeof(Decoded), Disparity::Negative).Code != Status::InvalidArgument ||
			!Codec::Encode(nullptr, 0, nullptr, 0, Disparity::Negative).IsSuccess() ||
			!Codec::Decode(nullptr, 0, nullptr, 0, Disparity::Positive).IsSuccess() ||
			Codec::GetEncodedBufferSize(SIZE_MAX).Code != Status::SizeOverflow) return Fail(F("errors"), 0);
		Serial.println(F("PASS 8B/10B"));
		return true;
	}

	LINE_CODING_NOINLINE MicroPrimitive::LineCoding::EightBTenB::Result Encode(size_t length)
	{
		return Codec::Encode(Input, length, Encoded, sizeof(Encoded), Disparity::Negative);
	}

	LINE_CODING_NOINLINE MicroPrimitive::LineCoding::EightBTenB::Result Decode(size_t length)
	{
		return Codec::Decode(Encoded, Codec::GetEncodedBufferSize(length).Length, Decoded, sizeof(Decoded), Disparity::Negative);
	}

	bool BenchmarkOperation(size_t length, bool encode)
	{
		const size_t expected = encode ? Codec::GetEncodedBufferSize(length).Length : length;
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < 256; ++i)
		{
			LINE_CODING_BARRIER();
			const auto result = encode ? Encode(length) : Decode(length);
			if (!result.IsSuccess() || result.Length != expected) return Fail(F("benchmark"), length);
			sum += static_cast<uint32_t>(result.Length);
		}
		LINE_CODING_BARRIER();
		const uint32_t elapsed = micros() - start;
		if (!encode && memcmp(Input, Decoded, length) != 0) return Fail(F("benchmark decode"), length);
		ResultSink = sum;
		Serial.print(encode ? F("eight_b_ten_b_encode") : F("eight_b_ten_b_decode"));
		Serial.print(','); Serial.print(length); Serial.print(','); Serial.print(256); Serial.print(',');
		Serial.print(elapsed); Serial.print(','); Serial.println(ResultSink, HEX);
		return true;
	}

	bool Benchmark()
	{
		for (size_t i = 0; i < sizeof(Input); ++i) Input[i] = static_cast<uint8_t>(i * 37U + 11U);
		const size_t lengths[] = { 8, 16, 32 };
		for (size_t length : lengths)
			if (!BenchmarkOperation(length, true) || !BenchmarkOperation(length, false)) return false;
		return true;
	}
}

#endif
