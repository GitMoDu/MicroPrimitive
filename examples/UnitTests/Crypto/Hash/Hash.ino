#include <Arduino.h>
#include <MicroPrimitive.h>
#include <string.h>

namespace XoodyakUnitTest
{
	using Hasher = MicroPrimitive::Crypto::Hash::Xoodyak::Hasher;

	bool Test()
	{
		// Xoodyak-Hash known-answer vectors for messages 00..(length-1).
		const uint8_t expected[][Hasher::DigestSize] = {
			{ 0xea, 0x15, 0x2f, 0x2b, 0x47, 0xbc, 0xe2, 0x4e, 0xfb, 0x66, 0xc4, 0x79, 0xd4, 0xad, 0xf1, 0x7b, 0xd3, 0x24, 0xd8, 0x06, 0xe8, 0x5f, 0xf7, 0x5e, 0xe3, 0x69, 0xee, 0x50, 0xdc, 0x8f, 0x8b, 0xd1 },
			{ 0x9e, 0xa6, 0x95, 0x34, 0x7c, 0xdd, 0xdf, 0xf9, 0xbc, 0x63, 0xec, 0xe3, 0x0f, 0xe2, 0x31, 0x44, 0x1d, 0x58, 0x17, 0x68, 0xfe, 0x22, 0x3d, 0xd6, 0xbd, 0x73, 0x67, 0x09, 0x4f, 0xd2, 0x16, 0xb3 },
			{ 0x20, 0x59, 0x3b, 0x39, 0xbb, 0x6d, 0x59, 0x50, 0x19, 0x33, 0x16, 0x01, 0x24, 0x44, 0x11, 0x32, 0x3f, 0x71, 0x30, 0x85, 0xbb, 0x1a, 0x30, 0x21, 0x8c, 0x97, 0x2b, 0x96, 0xd9, 0xb7, 0xb7, 0xb3 }
		};
		const size_t lengths[] = { 0, 16, 17 };
		uint8_t message[33];
		uint8_t digest[Hasher::DigestSize];
		uint8_t reference[64];
		uint8_t output[64];
		for (size_t i = 0; i < sizeof(message); ++i) message[i] = static_cast<uint8_t>(i);

		for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i)
		{
			Serial.print(F("Testing vector length "));
			Serial.println(lengths[i]);
			Serial.flush();
			Hasher::Hash(message, lengths[i], digest);
			if (memcmp(digest, expected[i], sizeof(digest)) != 0) return false;
			for (size_t split = 0; split <= lengths[i]; ++split)
			{
				Hasher hasher;
				hasher.Update(message, split);
				const Hasher::SavedState saved = hasher.GetState();
				hasher.Update(message + split, lengths[i] - split);
				hasher.Digest(digest);
				if (memcmp(digest, expected[i], sizeof(digest)) != 0) return false;
				hasher.Digest(digest);
				if (memcmp(digest, expected[i], sizeof(digest)) != 0) return false;
				hasher.Reset();
				hasher.SetState(saved);
				hasher.Update(message + split, lengths[i] - split);
				hasher.Digest(digest);
				if (memcmp(digest, expected[i], sizeof(digest)) != 0) return false;
			}
		}

		Serial.println(F("Testing XOF and state"));
		Serial.flush();
		Hasher hasher;
		hasher.Update(message, sizeof(message));
		const Hasher::SavedState saved = hasher.GetState();
		hasher.Digest(digest);
		hasher.Squeeze(reference, sizeof(reference));
		if (memcmp(digest, reference, sizeof(digest)) != 0) return false;
		hasher.SetState(saved);
		hasher.Squeeze(output, 15);
		hasher.Digest(digest);
		if (memcmp(digest, reference + 15, sizeof(digest)) != 0) return false;
		hasher.Squeeze(nullptr, 0);
		hasher.Update(nullptr, 0);
		hasher.Squeeze(output + 15, sizeof(output) - 15);
		if (memcmp(reference, output, sizeof(output)) != 0) return false;
		const Hasher::SavedState squeezed = hasher.GetState();
		hasher.Update(message, 1);
		hasher.Squeeze(reference, sizeof(reference));
		hasher.SetState(squeezed);
		hasher.Update(message, 1);
		hasher.Squeeze(output, sizeof(output));
		if (memcmp(reference, output, sizeof(output)) != 0) return false;

		Serial.println(F("Testing reset and integer updates"));
		Serial.flush();
		hasher.Reset();
		hasher.Digest(digest);
		if (memcmp(digest, expected[0], sizeof(digest)) != 0) return false;
		hasher.Update(static_cast<uint8_t>(0x12));
		hasher.Update(static_cast<uint16_t>(0x3456));
		hasher.Update(static_cast<uint32_t>(0x789abcdeUL));
		hasher.Digest(digest);
		const uint8_t littleEndian[] = { 0x12, 0x56, 0x34, 0xde, 0xbc, 0x9a, 0x78 };
		Hasher::Hash(littleEndian, sizeof(littleEndian), output);
		return memcmp(digest, output, sizeof(digest)) == 0;
	}

	void Benchmark()
	{
		const uint16_t iterations = 32;
		uint8_t message[16]{};
		uint8_t output[32];
		uint32_t sum = 0;
		const uint32_t hashStart = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			Hasher::Hash(message, sizeof(message), output);
			sum += output[0];
		}
		const uint32_t hashUs = micros() - hashStart;
		const uint32_t xofStart = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			Hasher hasher;
			hasher.Update(message, sizeof(message));
			hasher.Squeeze(output, sizeof(output));
			sum += output[0];
		}
		const uint32_t xofUs = micros() - xofStart;
		Serial.println(F("algorithm,iterations,total_us"));
		Serial.print(F("xoodyak_hash_16_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(hashUs);
		Serial.print(F("xoodyak_xof_16_to_32_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(xofUs);
		Serial.print(F("result_sum,")); Serial.println(sum);
	}
}

void setup()
{
	Serial.begin(115200);
	delay(5000);
	Serial.println(F("Starting Xoodyak self-test"));
	Serial.flush();
	if (!XoodyakUnitTest::Test()) { Serial.println(F("FAIL Xoodyak")); return; }
	Serial.println(F("PASS Xoodyak"));
	XoodyakUnitTest::Benchmark();
	Serial.println(F("DONE"));
}

void loop()
{
}
