#ifndef MICRO_PRIMITIVE_SIPHASH_FAMILY_TESTS_H
#define MICRO_PRIMITIVE_SIPHASH_FAMILY_TESTS_H

#include "SipHashVectors.h"

namespace SipHashFamilyTests
{
	using Sip128 = MicroPrimitive::Crypto::Hash::SipHash::Hasher2_4_128;
	using Half32 = MicroPrimitive::Crypto::Hash::HalfSipHash::Hasher2_4_32;
	using Half64 = MicroPrimitive::Crypto::Hash::HalfSipHash::Hasher2_4_64;

	template <typename Hasher, typename Result>
	bool TestInteger(const uint8_t* key, const uint8_t* message, const uint8_t (*vectors)[sizeof(Result)])
	{
		for (uint8_t length = 0; length < 64; ++length)
		{
			Result expected = 0;
			for (uint8_t i = 0; i < sizeof(Result); ++i)
				expected |= static_cast<Result>(SipHashVectors::Read(&vectors[length][i])) << (8 * i);
			if (Hasher::Hash(key, message, length) != expected ||
				Hasher::template HashTruncated<uint8_t>(key, message, length) != static_cast<uint8_t>(expected) ||
				Hasher::template HashTruncated<uint16_t>(key, message, length) != static_cast<uint16_t>(expected) ||
				Hasher::template HashTruncated<uint32_t>(key, message, length) != static_cast<uint32_t>(expected) ||
				Hasher::template HashTruncated<Result>(key, message, length) != expected) return false;
			for (uint8_t split = 0; split <= length; ++split)
			{
				Hasher hasher(key);
				hasher.Update(message, split);
				const typename Hasher::SavedState saved = hasher.GetState();
				const Result prefix = hasher.Digest();
				hasher.Update(nullptr, 0);
				hasher.Update(message + split, length - split);
				if (hasher.Digest() != expected || hasher.Digest() != expected ||
					hasher.template DigestTruncated<uint32_t>() != static_cast<uint32_t>(expected) ||
					hasher.template DigestTruncated<Result>() != expected) return false;
				hasher.Reset(key);
				if (hasher.Digest() != Hasher::Hash(key, nullptr, 0)) return false;
				hasher.SetState(saved);
				if (hasher.Digest() != prefix) return false;
				hasher.Update(message + split, length - split);
				if (hasher.Digest() != expected) return false;
			}
		}
		uint8_t otherKey[Hasher::KeySize];
		for (uint8_t i = 0; i < sizeof(otherKey); ++i) otherKey[i] = static_cast<uint8_t>(key[i] ^ 0xff);
		Hasher rekeyed(key);
		rekeyed.Update(message, 13);
		rekeyed.Reset(otherKey);
		rekeyed.Update(message, 17);
		return rekeyed.Digest() == Hasher::Hash(otherKey, message, 17);
	}

	bool Test128(const uint8_t* key, const uint8_t* message)
	{
		uint8_t expected[Sip128::DigestSize];
		uint8_t output[Sip128::DigestSize + 1];
		for (uint8_t length = 0; length < 64; ++length)
		{
			for (uint8_t i = 0; i < sizeof(expected); ++i)
				expected[i] = SipHashVectors::Read(&SipHashVectors::vectors_sip128[length][i]);
			Sip128::Hash(key, message, length, output);
			if (memcmp(output, expected, sizeof(expected)) != 0) return false;
			uint64_t firstWord = 0;
			for (uint8_t i = 0; i < sizeof(firstWord); ++i)
				firstWord |= static_cast<uint64_t>(expected[i]) << (8 * i);
			if (Sip128::HashTruncated<uint8_t>(key, message, length) != static_cast<uint8_t>(firstWord) ||
				Sip128::HashTruncated<uint16_t>(key, message, length) != static_cast<uint16_t>(firstWord) ||
				Sip128::HashTruncated<uint32_t>(key, message, length) != static_cast<uint32_t>(firstWord) ||
				Sip128::HashTruncated<uint64_t>(key, message, length) != firstWord) return false;
			Sip128 hasher(key);
			hasher.Update(message, length);
			for (uint8_t n = 0; n <= Sip128::DigestSize; ++n)
			{
				memset(output, 0xa5, sizeof(output));
				if (!hasher.DigestTruncated(output, n) || memcmp(output, expected, n) != 0 || output[n] != 0xa5) return false;
				memset(output, 0xa5, sizeof(output));
				if (!Sip128::HashTruncated(key, message, length, output, n) || memcmp(output, expected, n) != 0 || output[n] != 0xa5) return false;
			}
			memset(output, 0xa5, sizeof(output));
			if (!hasher.DigestTruncated(nullptr, 0) || hasher.DigestTruncated(nullptr, 1) ||
				!Sip128::HashTruncated(key, message, length, nullptr, 0) || Sip128::HashTruncated(key, message, length, nullptr, 1) ||
				hasher.DigestTruncated(output, sizeof(output)) || Sip128::HashTruncated(key, message, length, output, sizeof(output))) return false;
			for (uint8_t i = 0; i < sizeof(output); ++i) if (output[i] != 0xa5) return false;
			for (uint8_t split = 0; split <= length; ++split)
			{
				Sip128 partial(key);
				partial.Update(message, split);
				const Sip128::SavedState saved = partial.GetState();
				partial.Update(nullptr, 0);
				partial.Update(message + split, length - split);
				partial.Digest(output);
				if (memcmp(output, expected, sizeof(expected)) != 0 || partial.DigestTruncated<uint64_t>() != firstWord) return false;
				partial.Digest(output);
				if (memcmp(output, expected, sizeof(expected)) != 0) return false;
				partial.Reset(key);
				partial.Digest(output);
				uint8_t empty[Sip128::DigestSize];
				Sip128::Hash(key, nullptr, 0, empty);
				if (memcmp(output, empty, sizeof(empty)) != 0) return false;
				partial.SetState(saved);
				partial.Update(message + split, length - split);
				partial.Digest(output);
				if (memcmp(output, expected, sizeof(expected)) != 0) return false;
			}
		}
		uint8_t otherKey[Sip128::KeySize];
		for (uint8_t i = 0; i < sizeof(otherKey); ++i) otherKey[i] = static_cast<uint8_t>(key[i] ^ 0xff);
		Sip128 rekeyed(key);
		rekeyed.Update(message, 13);
		rekeyed.Reset(otherKey);
		rekeyed.Update(message, 17);
		rekeyed.Digest(output);
		Sip128::Hash(otherKey, message, 17, expected);
		return memcmp(output, expected, sizeof(expected)) == 0;
	}

	bool TestLengthWrap(const uint8_t* key)
	{
		using Sip64 = MicroPrimitive::Crypto::Hash::SipHash::Hasher2_4_64;
		// Generated with the upstream reference implementation for lengths 255, 256 and 257.
		const uint64_t sip64[] = { 0xa9c169fec74db21aULL, 0x999d0526d2a7bfd7ULL, 0x8a817b8d55b29748ULL };
		const uint32_t half32[] = { 0x51583d41UL, 0x11afb19eUL, 0xe10cc330UL };
		const uint64_t half64[] = { 0xa2e1950ecf770242ULL, 0x0b583825e158df7aULL, 0x8bb78d47b9cd41b7ULL };
		const uint8_t sip128[][16] = {
			{ 0x1c, 0x9b, 0xb6, 0x75, 0x28, 0x16, 0x5f, 0x8e, 0x46, 0x82, 0x48, 0xe3, 0x79, 0x9b, 0x0e, 0xab },
			{ 0x67, 0xa0, 0x03, 0x04, 0xd3, 0x83, 0x4c, 0x46, 0x12, 0xea, 0xee, 0x7b, 0x5f, 0x57, 0x9a, 0xcb },
			{ 0x1b, 0x25, 0xfe, 0xe1, 0xef, 0x6f, 0xbb, 0x23, 0x17, 0x9c, 0x26, 0x05, 0x6c, 0x29, 0x95, 0xfc }
		};
		uint8_t message[257];
		uint8_t output[Sip128::DigestSize];
		for (size_t i = 0; i < sizeof(message); ++i) message[i] = static_cast<uint8_t>(i);
		for (uint8_t n = 0; n < 3; ++n)
		{
			const size_t length = 255 + n;
			const size_t splits[] = { 0, 1, 3, 4, 7, 8, 254, 255, length };
			for (uint8_t i = 0; i < sizeof(splits) / sizeof(splits[0]); ++i)
			{
				const size_t split = splits[i];
				Sip64 s64(key); Sip128 s128(key); Half32 h32(key); Half64 h64(key);
				s64.Update(message, split); s64.Update(message + split, length - split);
				s128.Update(message, split); s128.Update(message + split, length - split);
				h32.Update(message, split); h32.Update(message + split, length - split);
				h64.Update(message, split); h64.Update(message + split, length - split);
				s128.Digest(output);
				if (s64.Digest() != sip64[n] || h32.Digest() != half32[n] || h64.Digest() != half64[n] ||
					memcmp(output, sip128[n], sizeof(output)) != 0) return false;
			}
		}
		return true;
	}

	bool Test()
	{
		uint8_t key[16];
		uint8_t message[64];
		for (uint8_t i = 0; i < sizeof(key); ++i) key[i] = i;
		for (uint8_t i = 0; i < sizeof(message); ++i) message[i] = i;
		Serial.println(F("Testing SipHash-64 vectors")); Serial.flush();
		if (!TestInteger<MicroPrimitive::Crypto::Hash::SipHash::Hasher2_4_64, uint64_t>(key, message, SipHashVectors::vectors_sip64)) return false;
		Serial.println(F("Testing SipHash-128 vectors")); Serial.flush();
		if (!Test128(key, message)) return false;
		Serial.println(F("Testing HalfSipHash-32 vectors")); Serial.flush();
		if (!TestInteger<Half32, uint32_t>(key, message, SipHashVectors::vectors_hsip32)) return false;
		Serial.println(F("Testing HalfSipHash-64 vectors")); Serial.flush();
		if (!TestInteger<Half64, uint64_t>(key, message, SipHashVectors::vectors_hsip64)) return false;
		return TestLengthWrap(key);
	}

	template <typename Hasher, typename Result>
	DEMO_NOINLINE Result Compute(const uint8_t* key, const uint8_t* message, size_t length)
	{
		return Hasher::Hash(key, message, length);
	}

	DEMO_NOINLINE uint32_t ComputeHalf64Truncated(const uint8_t* key, const uint8_t* message, size_t length)
	{
		return Half64::HashTruncated<uint32_t>(key, message, length);
	}

	DEMO_NOINLINE void Compute128(const uint8_t* key, const uint8_t* message, size_t length, uint8_t* output)
	{
		Sip128::Hash(key, message, length, output);
	}

	DEMO_NOINLINE bool Compute128Truncated(const uint8_t* key, const uint8_t* message, size_t length, uint8_t* output)
	{
		return Sip128::HashTruncated(key, message, length, output, 8);
	}

	template <typename Hasher, typename Result>
	void BenchmarkInteger(const char* label, const uint8_t* key)
	{
		const uint16_t iterations = 32;
		uint8_t message[16]{};
		uint32_t lowSum = 0;
		uint32_t highSum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			DEMO_BARRIER();
			const uint64_t value = Compute<Hasher, Result>(key, message, sizeof(message));
			lowSum += static_cast<uint32_t>(value);
			highSum += static_cast<uint32_t>(value >> 32);
		}
		const uint32_t elapsed = micros() - start;
		Serial.print(label); Serial.print(','); Serial.print(iterations); Serial.print(','); Serial.println(elapsed);
		Serial.print(label); Serial.print(F("_low32_sum,")); Serial.println(lowSum);
		Serial.print(label); Serial.print(F("_high32_sum,")); Serial.println(highSum);
	}

	bool Benchmark()
	{
		const uint16_t iterations = 32;
		uint8_t key[16];
		for (uint8_t i = 0; i < sizeof(key); ++i) key[i] = i;
		BenchmarkInteger<Half32, uint32_t>("halfsiphash_2_4_32_16_bytes", key);
		BenchmarkInteger<Half64, uint64_t>("halfsiphash_2_4_64_16_bytes", key);
		uint8_t message[16]{};
		uint32_t sum = 0;
		uint32_t start = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			DEMO_BARRIER();
			sum += ComputeHalf64Truncated(key, message, sizeof(message));
		}
		uint32_t elapsed = micros() - start;
		Serial.print(F("halfsiphash_2_4_64_16_bytes_to_32_bits,")); Serial.print(iterations); Serial.print(','); Serial.println(elapsed);
		Serial.print(F("halfsiphash_truncated_sum,")); Serial.println(sum);
		uint8_t output[Sip128::DigestSize];
		sum = 0;
		start = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			DEMO_BARRIER();
			Compute128(key, message, sizeof(message), output);
			DEMO_BARRIER();
			for (uint8_t j = 0; j < sizeof(output); ++j) sum += output[j];
		}
		elapsed = micros() - start;
		Serial.print(F("siphash_2_4_128_16_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(elapsed);
		Serial.print(F("siphash128_sum,")); Serial.println(sum);
		sum = 0;
		start = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			DEMO_BARRIER();
			if (!Compute128Truncated(key, message, sizeof(message), output)) return false;
			DEMO_BARRIER();
			for (uint8_t j = 0; j < 8; ++j) sum += output[j];
		}
		elapsed = micros() - start;
		Serial.print(F("siphash_2_4_128_16_bytes_to_8_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(elapsed);
		Serial.print(F("siphash128_truncated_sum,")); Serial.println(sum);
		return true;
	}
}

#endif
