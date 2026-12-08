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

namespace CrcUnitTest
{
	using Crc8Autosar = MicroPrimitive::Crc::Crc8Autosar::Calculator;
	using Crc16Ibm3740 = MicroPrimitive::Crc::Crc16Ibm3740::Calculator;
	using Crc16T10Dif = MicroPrimitive::Crc::Crc16T10Dif::Calculator;
	using Crc32C = MicroPrimitive::Crc::Crc32C::Calculator;
	using Crc64Ecma182 = MicroPrimitive::Crc::Crc64Ecma182::Calculator;

	const uint16_t Iterations = 256;
	uint8_t Bytes[128];
	volatile uint32_t ResultSink;
	volatile uint64_t ResultSink64;

	template <typename Algorithm>
	bool Test(const __FlashStringHelper* name, uint64_t expected, uint64_t empty)
	{
		const char message[] = "123456789";
		if (Algorithm::Checksum(message, 9) != expected || Algorithm::Checksum(nullptr, 0) != empty)
		{
			Serial.print(F("FAIL known vector: "));
			Serial.println(name);
			return false;
		}

		for (size_t length = 0; length <= 33; ++length)
		{
			const auto digest = Algorithm::Checksum(Bytes, length);
			for (size_t split = 0; split <= length; ++split)
			{
				Algorithm crc;
				crc.Update(Bytes, split);
				const auto prefixDigest = crc.Digest();
				const typename Algorithm::SavedState saved = crc.GetState();
				crc.Update(nullptr, 0);
				crc.Update(Bytes + split, length - split);
				const auto streamed = crc.Digest();
				if (streamed != digest || crc.Digest() != streamed)
				{
					Serial.print(F("FAIL streaming: "));
					Serial.println(name);
					return false;
				}
				crc.Reset();
				if (crc.Digest() != empty)
				{
					Serial.print(F("FAIL reset: "));
					Serial.println(name);
					return false;
				}
				crc.Update(Bytes, sizeof(Bytes));
				crc.SetState(saved);
				if (crc.Digest() != prefixDigest)
				{
					Serial.print(F("FAIL state restore: "));
					Serial.println(name);
					return false;
				}
				crc.Update(Bytes + split, length - split);
				if (crc.Digest() != digest)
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

	template <typename Algorithm>
	DEMO_NOINLINE auto Compute(size_t length) -> decltype(Algorithm::Checksum(Bytes, length))
	{
		return Algorithm::Checksum(Bytes, length);
	}

	void StoreAndPrint(uint32_t sum)
	{
		ResultSink = sum;
		Serial.println(ResultSink, HEX);
	}

	void StoreAndPrint(uint64_t sum)
	{
		ResultSink64 = sum;
		const uint64_t result = ResultSink64;
		for (int8_t shift = 60; shift >= 0; shift -= 4)
		{
			const uint8_t digit = static_cast<uint8_t>((result >> shift) & 0x0f);
			Serial.print(static_cast<char>(digit < 10 ? '0' + digit : 'A' + digit - 10));
		}
		Serial.println(F(""));
	}

	template <typename Algorithm>
	void Benchmark(const __FlashStringHelper* name, size_t length)
	{
		using Sum = decltype(uint32_t{} + Algorithm::Checksum(Bytes, length));
		Sum sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			DEMO_BARRIER();
			sum += Compute<Algorithm>(length);
		}
		const uint32_t elapsed = micros() - start;
		Serial.print(name);
		Serial.print(',');
		Serial.print(length);
		Serial.print(',');
		Serial.print(Iterations);
		Serial.print(',');
		Serial.print(elapsed);
		Serial.print(',');
		StoreAndPrint(sum);
	}

	void Run()
	{
		Serial.println(F("MicroPrimitive Crc: unit tests and benchmark"));
		for (size_t i = 0; i < sizeof(Bytes); ++i)
		{
			Bytes[i] = static_cast<uint8_t>(i * 37U + 11U);
		}
		if (!Test<Crc8Autosar>(F("crc8_autosar_bytewise"), 0xdf, 0) ||
			!Test<Crc16Ibm3740>(F("crc16_ibm3740_bytewise"), 0x29b1, 0xffff) ||
			!Test<Crc16T10Dif>(F("crc16_t10dif_bytewise"), 0xd0db, 0) ||
			!Test<Crc32C>(F("crc32c_bytewise"), 0xe3069283UL, 0) ||
			!Test<Crc64Ecma182>(F("crc64_ecma182_bytewise"), 0x6c40df5f0b497347ULL, 0))
		{
			Serial.println(F("FAIL self-test; benchmark aborted"));
			return;
		}
		Serial.println(F("PASS self-test"));
		Serial.println(F("algorithm,bytes,iterations,total_us,result_sum_hex"));
		const size_t lengths[] = { 8, 16, 64, 128 };
		for (size_t length : lengths)
		{
			Benchmark<Crc8Autosar>(F("crc8_autosar_bytewise"), length);
			Benchmark<Crc16Ibm3740>(F("crc16_ibm3740_bytewise"), length);
			Benchmark<Crc16T10Dif>(F("crc16_t10dif_bytewise"), length);
			Benchmark<Crc32C>(F("crc32c_bytewise"), length);
			Benchmark<Crc64Ecma182>(F("crc64_ecma182_bytewise"), length);
		}
		Serial.println(F("DONE"));
	}
}

void setup()
{
	Serial.begin(115200);
	delay(2000);
	CrcUnitTest::Run();
}

void loop()
{
}
