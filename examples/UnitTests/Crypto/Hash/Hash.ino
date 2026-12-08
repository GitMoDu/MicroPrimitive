#include <Arduino.h>
#include <MicroPrimitive.h>
#include <string.h>

#if defined(__GNUC__)
#define DEMO_NOINLINE __attribute__((noinline))
#define DEMO_BARRIER() asm volatile("" ::: "memory")
#elif defined(_MSC_VER)
#include <intrin.h>
#define DEMO_NOINLINE __declspec(noinline)
#define DEMO_BARRIER() _ReadWriteBarrier()
#else
#error This benchmark requires a supported compiler memory barrier.
#endif

#include "SipHashFamilyTests.h"

namespace SipHashUnitTest
{
	using Hasher = MicroPrimitive::Crypto::Hash::SipHash::Hasher2_4_64;

	bool Test()
	{
		const uint8_t key[Hasher::KeySize] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
		const uint64_t expected[] = {
			0x726fdb47dd0e0e31ULL, 0x74f839c593dc67fdULL, 0xab0200f58b01d137ULL,
			0x93f5f5799a932462ULL, 0xa129ca6149be45e5ULL, 0x3f2acc7f57c29bdbULL,
			0x958a324ceb064572ULL
		};
		const size_t lengths[] = { 0, 1, 7, 8, 15, 16, 63 };
		uint8_t message[64];
		for (size_t i = 0; i < sizeof(message); ++i)
			message[i] = static_cast<uint8_t>(i);

		for (size_t vector = 0; vector < sizeof(lengths) / sizeof(lengths[0]); ++vector)
		{
			const size_t length = lengths[vector];
			if (Hasher::Hash(key, message, length) != expected[vector] ||
				Hasher::HashTruncated<uint8_t>(key, message, length) != static_cast<uint8_t>(expected[vector]) ||
				Hasher::HashTruncated<uint16_t>(key, message, length) != static_cast<uint16_t>(expected[vector]) ||
				Hasher::HashTruncated<uint32_t>(key, message, length) != static_cast<uint32_t>(expected[vector]) ||
				Hasher::HashTruncated<uint64_t>(key, message, length) != expected[vector])
				return false;

			for (size_t split = 0; split <= length; ++split)
			{
				Hasher hasher(key);
				hasher.Update(message, split);
				const Hasher::SavedState saved = hasher.GetState();
				const uint64_t prefix = hasher.Digest();
				hasher.Update(nullptr, 0);
				hasher.Update(message + split, length - split);
				if (hasher.DigestTruncated<uint8_t>() != static_cast<uint8_t>(expected[vector]) ||
					hasher.DigestTruncated<uint16_t>() != static_cast<uint16_t>(expected[vector]) ||
					hasher.DigestTruncated<uint32_t>() != static_cast<uint32_t>(expected[vector]) ||
					hasher.DigestTruncated<uint64_t>() != expected[vector] ||
					hasher.Digest() != expected[vector] || hasher.Digest() != expected[vector])
					return false;
				hasher.Reset(key);
				if (hasher.Digest() != expected[0])
					return false;
				hasher.SetState(saved);
				if (hasher.Digest() != prefix)
					return false;
				hasher.Update(message + split, length - split);
				if (hasher.Digest() != expected[vector])
					return false;
			}
		}
		return true;
	}

	DEMO_NOINLINE uint64_t Compute(const uint8_t* key, const uint8_t* message, size_t length)
	{
		return Hasher::Hash(key, message, length);
	}

	DEMO_NOINLINE uint32_t ComputeTruncated(const uint8_t* key, const uint8_t* message, size_t length)
	{
		return Hasher::HashTruncated<uint32_t>(key, message, length);
	}

	void Benchmark()
	{
		const uint16_t iterations = 32;
		const uint8_t key[Hasher::KeySize] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
		uint8_t message[16]{};
		uint32_t lowSum = 0;
		uint32_t highSum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			DEMO_BARRIER();
			const uint64_t result = Compute(key, message, sizeof(message));
			lowSum += static_cast<uint32_t>(result);
			highSum += static_cast<uint32_t>(result >> 32);
		}
		const uint32_t elapsed = micros() - start;
		uint32_t truncatedSum = 0;
		const uint32_t truncatedStart = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			DEMO_BARRIER();
			truncatedSum += ComputeTruncated(key, message, sizeof(message));
		}
		const uint32_t truncatedElapsed = micros() - truncatedStart;
		Serial.print(F("siphash_2_4_16_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(elapsed);
		Serial.print(F("siphash_low32_sum,")); Serial.println(lowSum);
		Serial.print(F("siphash_high32_sum,")); Serial.println(highSum);
		Serial.print(F("siphash_2_4_16_bytes_to_32_bits,")); Serial.print(iterations); Serial.print(','); Serial.println(truncatedElapsed);
		Serial.print(F("siphash_truncated_result_sum,")); Serial.println(truncatedSum);
	}
}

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

		Hasher empty;
		if (empty.DigestTruncated<uint8_t>() != 0xea || empty.DigestTruncated<uint16_t>() != 0x15ea ||
			empty.DigestTruncated<uint32_t>() != 0x2b2f15eaUL || empty.DigestTruncated<uint64_t>() != 0x4ee2bc472b2f15eaULL ||
			Hasher::HashTruncated<uint8_t>(nullptr, 0) != 0xea || Hasher::HashTruncated<uint16_t>(nullptr, 0) != 0x15ea ||
			Hasher::HashTruncated<uint32_t>(nullptr, 0) != 0x2b2f15eaUL ||
			Hasher::HashTruncated<uint64_t>(nullptr, 0) != 0x4ee2bc472b2f15eaULL) return false;
		for (size_t length = 0; length <= Hasher::DigestSize; ++length)
		{
			memset(output, 0xa5, sizeof(output));
			if (!empty.DigestTruncated(output, length) || memcmp(output, expected[0], length) != 0 || output[length] != 0xa5) return false;
			memset(output, 0xa5, sizeof(output));
			if (!Hasher::HashTruncated(nullptr, 0, output, length) || memcmp(output, expected[0], length) != 0 || output[length] != 0xa5) return false;
		}
		memset(output, 0xa5, sizeof(output));
		if (!empty.DigestTruncated(nullptr, 0) || empty.DigestTruncated(nullptr, 1) ||
			!Hasher::HashTruncated(nullptr, 0, nullptr, 0) || Hasher::HashTruncated(nullptr, 0, nullptr, 1) ||
			empty.DigestTruncated(output, Hasher::DigestSize + 1) ||
			Hasher::HashTruncated(nullptr, 0, output, Hasher::DigestSize + 1) || output[0] != 0xa5) return false;
		empty.Digest(digest);
		if (memcmp(digest, expected[0], sizeof(digest)) != 0) return false;

		for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i)
		{
			Serial.print(F("Testing vector length "));
			Serial.println(lengths[i]);
			Serial.flush();
			Hasher::Hash(message, lengths[i], digest);
			if (memcmp(digest, expected[i], sizeof(digest)) != 0 ||
				!Hasher::HashTruncated(message, lengths[i], output, 17) || memcmp(output, expected[i], 17) != 0 ||
				Hasher::HashTruncated<uint8_t>(message, lengths[i]) != expected[i][0] ||
				Hasher::HashTruncated<uint16_t>(message, lengths[i]) != static_cast<uint16_t>(expected[i][0] | (static_cast<uint16_t>(expected[i][1]) * 256U))) return false;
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
		uint8_t preview[17];
		if (!hasher.DigestTruncated(preview, sizeof(preview)) || memcmp(preview, reference + 15, sizeof(preview)) != 0 ||
			hasher.DigestTruncated<uint16_t>() != static_cast<uint16_t>(reference[15] | (static_cast<uint16_t>(reference[16]) * 256U))) return false;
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

	DEMO_NOINLINE void ComputeHash(const uint8_t* message, size_t length, uint8_t* output)
	{
		Hasher::Hash(message, length, output);
	}

	DEMO_NOINLINE void ComputeXof(const uint8_t* message, size_t length, uint8_t* output, size_t outputLength)
	{
		Hasher hasher;
		hasher.Update(message, length);
		hasher.Squeeze(output, outputLength);
	}

	DEMO_NOINLINE bool ComputeTruncated(const uint8_t* message, size_t length, uint8_t* output, size_t outputLength)
	{
		return Hasher::HashTruncated(message, length, output, outputLength);
	}

	bool Benchmark()
	{
		const uint16_t iterations = 32;
		uint8_t message[16]{};
		uint8_t output[32];
		uint32_t hashSum = 0;
		const uint32_t hashStart = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			DEMO_BARRIER();
			ComputeHash(message, sizeof(message), output);
			DEMO_BARRIER();
			for (uint8_t j = 0; j < sizeof(output); ++j) hashSum += output[j];
		}
		const uint32_t hashUs = micros() - hashStart;
		uint32_t xofSum = 0;
		const uint32_t xofStart = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			DEMO_BARRIER();
			ComputeXof(message, sizeof(message), output, sizeof(output));
			DEMO_BARRIER();
			for (uint8_t j = 0; j < sizeof(output); ++j) xofSum += output[j];
		}
		const uint32_t xofUs = micros() - xofStart;
		uint8_t truncated[16];
		uint32_t truncatedSum = 0;
		const uint32_t truncatedStart = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			DEMO_BARRIER();
			if (!ComputeTruncated(message, sizeof(message), truncated, sizeof(truncated)))
			{
				Serial.println(F("FAIL Xoodyak truncated benchmark"));
				return false;
			}
			DEMO_BARRIER();
			for (uint8_t j = 0; j < sizeof(truncated); ++j) truncatedSum += truncated[j];
		}
		const uint32_t truncatedUs = micros() - truncatedStart;
		Serial.print(F("xoodyak_hash_16_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(hashUs);
		Serial.print(F("xoodyak_hash_result_sum,")); Serial.println(hashSum);
		Serial.print(F("xoodyak_xof_16_to_32_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(xofUs);
		Serial.print(F("xoodyak_xof_result_sum,")); Serial.println(xofSum);
		Serial.print(F("xoodyak_hash_16_bytes_to_16_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(truncatedUs);
		Serial.print(F("xoodyak_truncated_result_sum,")); Serial.println(truncatedSum);
		return true;
	}
}

void setup()
{
	Serial.begin(115200);
	delay(5000);
	Serial.println(F("Starting SipHash-2-4 self-test"));
	Serial.flush();
	if (!SipHashUnitTest::Test()) { Serial.println(F("FAIL SipHash-2-4")); return; }
	Serial.println(F("PASS SipHash-2-4"));
	Serial.println(F("Starting SipHash family vectors"));
	Serial.flush();
	if (!SipHashFamilyTests::Test()) { Serial.println(F("FAIL SipHash family vectors")); return; }
	Serial.println(F("PASS SipHash family vectors"));
	Serial.println(F("Starting Xoodyak self-test"));
	Serial.flush();
	if (!XoodyakUnitTest::Test()) { Serial.println(F("FAIL Xoodyak")); return; }
	Serial.println(F("PASS Xoodyak"));
	Serial.println(F("algorithm,iterations,total_us"));
	SipHashUnitTest::Benchmark();
	if (!SipHashFamilyTests::Benchmark()) { Serial.println(F("FAIL SipHash family benchmark")); return; }
	if (!XoodyakUnitTest::Benchmark()) return;
	Serial.println(F("DONE"));
}

void loop()
{
}
