#include <Arduino.h>
#include <MicroPrimitive.h>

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

namespace HashUnitTest
{
	using Jenkins8 = MicroPrimitive::Hash::Jenkins::Hasher8;
	using Jenkins16 = MicroPrimitive::Hash::Jenkins::Hasher16;
	using Jenkins32 = MicroPrimitive::Hash::Jenkins::Hasher32;
	using Jenkins8Fold16 = MicroPrimitive::Hash::Jenkins::Hasher8Fold16;
	using Jenkins8Fold32 = MicroPrimitive::Hash::Jenkins::Hasher8Fold32;
	using Jenkins16Fold32 = MicroPrimitive::Hash::Jenkins::Hasher16Fold32;
	using SeededXorShiftHash8 = MicroPrimitive::Hash::SeededXorShiftHash::Hasher8;
	using SeededXorShiftHash16 = MicroPrimitive::Hash::SeededXorShiftHash::Hasher16;
	using SeededXorShiftHash32 = MicroPrimitive::Hash::SeededXorShiftHash::Hasher32;
	using SeededXorShiftHash64 = MicroPrimitive::Hash::SeededXorShiftHash::Hasher64;

	const uint16_t Iterations = 256;
	uint8_t Bytes[128];
	volatile uint32_t ResultSink;

	template <typename Hasher, typename Result>
	bool TestTruncatedJenkins()
	{
		const char message[] = "abc";
		const auto expected = static_cast<Result>(Hasher::Hash(message, 3));
		Hasher hasher;
		hasher.Update(message, 1);
		hasher.template DigestTruncated<Result>();
		hasher.Update(message + 1, 2);
		return hasher.template DigestTruncated<Result>() == expected &&
			Hasher::template HashTruncated<Result>(message, 3) == expected;
	}

	template <typename Hasher, typename State, typename Result>
	bool TestTruncatedInteger(const State seed, const State value)
	{
		const Hasher hasher(seed);
		return hasher.template HashTruncated<Result>(value) == static_cast<Result>(hasher.Hash(value));
	}

	template <typename Hasher>
	bool Test(const __FlashStringHelper* name, uint32_t expected)
	{
		const char message[] = "abc";
		if (Hasher::Hash(message, 3) != expected || Hasher::Hash(nullptr, 0) != 0)
		{
			Serial.print(F("FAIL known vector: "));
			Serial.println(name);
			return false;
		}

		for (size_t length = 0; length <= 33; ++length)
		{
			const auto digest = Hasher::Hash(Bytes, length);
			for (size_t split = 0; split <= length; ++split)
			{
				Hasher hasher;
				hasher.Update(Bytes, split);
				const auto prefixDigest = hasher.Digest();
				const typename Hasher::SavedState saved = hasher.GetState();
				hasher.Update(nullptr, 0);
				hasher.Update(Bytes + split, length - split);
				const auto streamed = hasher.Digest();
				if (streamed != digest || hasher.Digest() != streamed)
				{
					Serial.print(F("FAIL streaming: "));
					Serial.println(name);
					return false;
				}
				hasher.Reset();
				if (hasher.Digest() != 0)
				{
					Serial.print(F("FAIL reset: "));
					Serial.println(name);
					return false;
				}
				hasher.Update(Bytes, sizeof(Bytes));
				hasher.SetState(saved);
				if (hasher.Digest() != prefixDigest)
				{
					Serial.print(F("FAIL state restore: "));
					Serial.println(name);
					return false;
				}
				hasher.Update(Bytes + split, length - split);
				if (hasher.Digest() != digest)
				{
					Serial.print(F("FAIL state continuation: "));
					Serial.println(name);
					return false;
				}
			}
		}
		Serial.print(F("PASS "));
		Serial.println(name);
		return true;
	}

	template <typename Hasher, typename State>
	bool TestNativeIntegerHash(const __FlashStringHelper* name, State seed, State value,
		State expected, State expectedOne, State expectedMax)
	{
		Hasher hash;
		if (hash.Hash(0) != 0 || hash.Hash(1) != expectedOne)
		{
			Serial.print(F("FAIL native integer hash: "));
			Serial.println(name);
			return false;
		}
		hash.SetSeed(seed);
		if (hash.Hash(value) != expected || hash.Hash(value) != expected)
		{
			Serial.print(F("FAIL native integer hash: "));
			Serial.println(name);
			return false;
		}
		const State max = static_cast<State>(~State{ 0 });
		hash.SetSeed(max);
		if (hash.Hash(max) != expectedMax)
		{
			Serial.print(F("FAIL native integer hash: "));
			Serial.println(name);
			return false;
		}
		hash.SetSeed(seed);
		if (hash.Hash(value) != expected)
		{
			Serial.print(F("FAIL native reseed: "));
			Serial.println(name);
			return false;
		}
		Serial.print(F("PASS "));
		Serial.println(name);
		return true;
	}

	template <typename Hasher>
	DEMO_NOINLINE uint32_t Compute(size_t length)
	{
		return Hasher::Hash(Bytes, length);
	}

	template <typename Hasher>
	DEMO_NOINLINE uint16_t ComputeTruncated(size_t length)
	{
		return Hasher::template HashTruncated<uint16_t>(Bytes, length);
	}

	template <typename Hasher>
	void Benchmark(const __FlashStringHelper* name, size_t length)
	{
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			DEMO_BARRIER();
			sum += Compute<Hasher>(length);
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
	}

	template <typename Hasher>
	void BenchmarkTruncated(const __FlashStringHelper* name, size_t length)
	{
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			DEMO_BARRIER();
			sum += ComputeTruncated<Hasher>(length);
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
	}

	template <typename Hasher, typename State>
	DEMO_NOINLINE State ComputeNativeInteger(const Hasher& hash, State value)
	{
		return hash.Hash(value);
	}

	template <typename Hasher>
	DEMO_NOINLINE uint16_t ComputeTruncatedInteger(const Hasher& hash, uint32_t value)
	{
		return hash.template HashTruncated<uint16_t>(value);
	}

	template <typename Hasher, typename State>
	void BenchmarkNativeInteger(const __FlashStringHelper* name, State seed)
	{
		const Hasher hash(seed);
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			DEMO_BARRIER();
			sum += static_cast<uint32_t>(ComputeNativeInteger(hash, static_cast<State>(i)));
		}
		const uint32_t elapsed = micros() - start;
		ResultSink = sum;
		Serial.print(name);
		Serial.print(',');
		Serial.print(sizeof(State));
		Serial.print(',');
		Serial.print(Iterations);
		Serial.print(',');
		Serial.print(elapsed);
		Serial.print(',');
		Serial.println(ResultSink, HEX);
	}

	void BenchmarkNativeInteger64(const uint64_t seed)
	{
		const SeededXorShiftHash64 hash(seed);
		uint64_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			DEMO_BARRIER();
			sum += ComputeNativeInteger(hash, static_cast<uint64_t>(i));
		}
		const uint32_t elapsed = micros() - start;
		Serial.print(F("seeded_xorshift64,8,"));
		Serial.print(Iterations);
		Serial.print(',');
		Serial.print(elapsed);
		Serial.print(',');
		for (int8_t shift = 60; shift >= 0; shift -= 4)
		{
			const uint8_t digit = static_cast<uint8_t>((sum >> shift) & 0x0f);
			Serial.print(static_cast<char>(digit < 10 ? '0' + digit : 'A' + digit - 10));
		}
		Serial.println(F(""));
	}

	void BenchmarkTruncatedInteger()
	{
		const SeededXorShiftHash32 hash(0x9abcdef0UL);
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			DEMO_BARRIER();
			sum += ComputeTruncatedInteger(hash, static_cast<uint32_t>(i));
		}
		const uint32_t elapsed = micros() - start;
		ResultSink = sum;
		Serial.print(F("seeded_xorshift32_to_16,4,"));
		Serial.print(Iterations);
		Serial.print(',');
		Serial.print(elapsed);
		Serial.print(',');
		Serial.println(ResultSink, HEX);
	}

	void Run()
	{
		Serial.println(F("MicroPrimitive Hash: unit tests and benchmark"));
		for (size_t i = 0; i < sizeof(Bytes); ++i)
		{
			Bytes[i] = static_cast<uint8_t>(i * 37U + 11U);
		}
		if (!TestTruncatedJenkins<Jenkins8, uint8_t>() ||
			!TestTruncatedJenkins<Jenkins8Fold16, uint8_t>() ||
			!TestTruncatedJenkins<Jenkins8Fold32, uint8_t>() ||
			!TestTruncatedJenkins<Jenkins16, uint8_t>() ||
			!TestTruncatedJenkins<Jenkins16, uint16_t>() ||
			!TestTruncatedJenkins<Jenkins16Fold32, uint8_t>() ||
			!TestTruncatedJenkins<Jenkins16Fold32, uint16_t>() ||
			!TestTruncatedJenkins<Jenkins32, uint8_t>() ||
			!TestTruncatedJenkins<Jenkins32, uint16_t>() ||
			!TestTruncatedJenkins<Jenkins32, uint32_t>() ||
			!TestTruncatedInteger<SeededXorShiftHash8, uint8_t, uint8_t>(0xf0, 0x10) ||
			!TestTruncatedInteger<SeededXorShiftHash16, uint16_t, uint8_t>(0xdef0, 0x3210) ||
			!TestTruncatedInteger<SeededXorShiftHash16, uint16_t, uint16_t>(0xdef0, 0x3210) ||
			!TestTruncatedInteger<SeededXorShiftHash32, uint32_t, uint8_t>(0x9abcdef0UL, 0x76543210UL) ||
			!TestTruncatedInteger<SeededXorShiftHash32, uint32_t, uint16_t>(0x9abcdef0UL, 0x76543210UL) ||
			!TestTruncatedInteger<SeededXorShiftHash32, uint32_t, uint32_t>(0x9abcdef0UL, 0x76543210UL) ||
			!TestTruncatedInteger<SeededXorShiftHash64, uint64_t, uint8_t>(0x123456789abcdef0ULL, 0xfedcba9876543210ULL) ||
			!TestTruncatedInteger<SeededXorShiftHash64, uint64_t, uint16_t>(0x123456789abcdef0ULL, 0xfedcba9876543210ULL) ||
			!TestTruncatedInteger<SeededXorShiftHash64, uint64_t, uint32_t>(0x123456789abcdef0ULL, 0xfedcba9876543210ULL) ||
			!TestTruncatedInteger<SeededXorShiftHash64, uint64_t, uint64_t>(0x123456789abcdef0ULL, 0xfedcba9876543210ULL))
		{
			Serial.println(F("FAIL truncated hash"));
			return;
		}
		if (!Test<Jenkins8>(F("joaat8_native"), 0xef) ||
			!Test<Jenkins8Fold16>(F("joaat8_fold16"), 0xdf) ||
			!Test<Jenkins8Fold32>(F("joaat8_fold32"), 0xba) ||
			!Test<Jenkins16>(F("joaat16_native"), 0x934c) ||
			!Test<Jenkins16Fold32>(F("joaat16_fold32"), 0xf248) ||
			!Test<Jenkins32>(F("joaat32_native"), 0xed131f5bUL) ||
			!TestNativeIntegerHash<SeededXorShiftHash8, uint8_t>(F("seeded_xorshift8"), 0xf0, 0x10, 0x15, 0x73, 0xf8) ||
			!TestNativeIntegerHash<SeededXorShiftHash16, uint16_t>(F("seeded_xorshift16"), 0xdef0, 0x3210, 0xd267, 0x458a, 0x15c0) ||
			!TestNativeIntegerHash<SeededXorShiftHash32, uint32_t>(F("seeded_xorshift32"), 0x9abcdef0UL, 0x76543210UL, 0xa7fb486dUL, 0x252129UL, 0xab9fb8c7UL) ||
			!TestNativeIntegerHash<SeededXorShiftHash64, uint64_t>(F("seeded_xorshift64"), UINT64_C(0x123456789abcdef0), UINT64_C(0xfedcba9876543210), UINT64_C(0xe807d2aaa8f7f18f), UINT64_C(0x244932249), UINT64_C(0x377d35469fea9517)))
		{
			Serial.println(F("FAIL self-test; benchmark aborted"));
			return;
		}
		Serial.println(F("PASS self-test"));
		Serial.println(F("algorithm,bytes,iterations,total_us,result_sum_hex"));
		const size_t lengths[] = { 8, 16, 64, 128 };
		for (size_t length : lengths)
		{
			Benchmark<Jenkins8>(F("joaat8_native"), length);
			Benchmark<Jenkins8Fold16>(F("joaat8_fold16"), length);
			Benchmark<Jenkins8Fold32>(F("joaat8_fold32"), length);
			Benchmark<Jenkins16>(F("joaat16_native"), length);
			Benchmark<Jenkins16Fold32>(F("joaat16_fold32"), length);
			Benchmark<Jenkins32>(F("joaat32_native"), length);
			BenchmarkTruncated<Jenkins32>(F("joaat32_to_16"), length);
		}
		BenchmarkNativeInteger<SeededXorShiftHash8, uint8_t>(F("seeded_xorshift8"), 0xf0);
		BenchmarkNativeInteger<SeededXorShiftHash16, uint16_t>(F("seeded_xorshift16"), 0xdef0);
		BenchmarkNativeInteger<SeededXorShiftHash32, uint32_t>(F("seeded_xorshift32"), 0x9abcdef0UL);
		BenchmarkNativeInteger64(0x123456789abcdef0ULL);
		BenchmarkTruncatedInteger();
		Serial.println(F("DONE"));
	}
}

void setup()
{
	Serial.begin(115200);
	delay(2000);
	HashUnitTest::Run();
}

void loop()
{
}
