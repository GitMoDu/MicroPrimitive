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

namespace ChecksumUnitTest
{
	using Fletcher16 = MicroPrimitive::Checksum::Fletcher::Calculator16;
	using Fletcher32 = MicroPrimitive::Checksum::Fletcher::Calculator32;

	const uint16_t Iterations = 256;
	uint8_t Bytes[128];
	volatile uint32_t ResultSink;

	uint32_t Reference16(size_t length)
	{
		uint32_t sum1 = 0;
		uint32_t sum2 = 0;
		for (size_t i = 0; i < length; ++i)
		{
			sum1 = (sum1 + Bytes[i]) % 255U;
			sum2 = (sum2 + sum1) % 255U;
		}
		return (sum2 << 8) | sum1;
	}

	uint32_t Reference32(size_t length)
	{
		uint32_t sum1 = 0;
		uint32_t sum2 = 0;
		for (size_t i = 0; i < length; i += 2)
		{
			uint32_t word = Bytes[i];
			if (i + 1 < length)
			{
				word |= static_cast<uint32_t>(Bytes[i + 1]) << 8;
			}
			sum1 = (sum1 + word) % 65535UL;
			sum2 = (sum2 + sum1) % 65535UL;
		}
		return (sum2 << 16) | sum1;
	}

	template <typename Checksum>
	bool Test(const __FlashStringHelper* name, uint32_t expected, uint32_t (*reference)(size_t))
	{
		const char message[] = "abc";
		if (Checksum::Checksum(message, 3) != expected || Checksum::Checksum(nullptr, 0) != 0)
		{
			Serial.print(F("FAIL known vector: "));
			Serial.println(name);
			return false;
		}
		for (size_t length = 0; length <= sizeof(Bytes); ++length)
		{
			if (Checksum::Checksum(Bytes, length) != reference(length))
			{
				Serial.print(F("FAIL modulo reference: "));
				Serial.println(name);
				return false;
			}
		}
		for (size_t length = 0; length <= 33; ++length)
		{
			const auto digest = Checksum::Checksum(Bytes, length);
			for (size_t split = 0; split <= length; ++split)
			{
				Checksum checksum;
				checksum.Update(Bytes, split);
				const auto prefixDigest = checksum.Digest();
				const typename Checksum::SavedState saved = checksum.GetState();
				checksum.Update(nullptr, 0);
				checksum.Update(Bytes + split, length - split);
				const auto streamed = checksum.Digest();
				if (streamed != digest || checksum.Digest() != streamed)
				{
					Serial.print(F("FAIL streaming: "));
					Serial.println(name);
					return false;
				}
				checksum.Reset();
				if (checksum.Digest() != 0)
				{
					Serial.print(F("FAIL reset: "));
					Serial.println(name);
					return false;
				}
				checksum.Update(Bytes, sizeof(Bytes));
				checksum.SetState(saved);
				if (checksum.Digest() != prefixDigest)
				{
					Serial.print(F("FAIL state restore: "));
					Serial.println(name);
					return false;
				}
				checksum.Update(Bytes + split, length - split);
				if (checksum.Digest() != digest)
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

	template <typename Checksum>
	DEMO_NOINLINE uint32_t Compute(size_t length)
	{
		return Checksum::Checksum(Bytes, length);
	}

	template <typename Checksum>
	void Benchmark(const __FlashStringHelper* name, size_t length)
	{
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			DEMO_BARRIER();
			sum += Compute<Checksum>(length);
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

	void Run()
	{
		Serial.println(F("MicroPrimitive Checksum: unit tests and benchmark"));
		for (size_t i = 0; i < sizeof(Bytes); ++i)
		{
			Bytes[i] = static_cast<uint8_t>(i * 37U + 11U);
		}
		if (!Test<Fletcher16>(F("fletcher16"), 0x4c27, Reference16) ||
			!Test<Fletcher32>(F("fletcher32_bytes"), 0xc52562c4UL, Reference32))
		{
			Serial.println(F("FAIL self-test; benchmark aborted"));
			return;
		}
		Serial.println(F("PASS self-test"));
		Serial.println(F("algorithm,bytes,iterations,total_us,result_sum_hex"));
		const size_t lengths[] = { 8, 16, 64, 128 };
		for (size_t length : lengths)
		{
			Benchmark<Fletcher16>(F("fletcher16"), length);
			Benchmark<Fletcher32>(F("fletcher32_bytes"), length);
		}
		Serial.println(F("DONE"));
	}
}

void setup()
{
	Serial.begin(115200);
	delay(2000);
	ChecksumUnitTest::Run();
}

void loop()
{
}
