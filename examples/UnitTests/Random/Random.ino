#include <Arduino.h>
#include <MicroPrimitive.h>

#if defined(__GNUC__)
#define RANDOM_NOINLINE __attribute__((noinline))
#define RANDOM_BARRIER() asm volatile("" ::: "memory")
#elif defined(_MSC_VER)
#include <intrin.h>
#define RANDOM_NOINLINE __declspec(noinline)
#define RANDOM_BARRIER() _ReadWriteBarrier()
#else
#error This benchmark requires a supported compiler memory barrier.
#endif

namespace RandomUnitTest
{
	using Pcg32 = MicroPrimitive::Random::Pcg::Generator32;
	const uint16_t Iterations = 256;
	volatile uint32_t ResultSink;

	bool Fail(const __FlashStringHelper* operation)
	{
		Serial.print(F("FAIL PCG32 "));
		Serial.println(operation);
		return false;
	}

	bool Test()
	{
		const uint32_t expected[] = { 0xa15c02b7UL, 0x7b47f409UL, 0xba1d3330UL, 0x83d2f293UL, 0xbfa4784bUL, 0xcbed606eUL };
		Pcg32 random(42, 54);
		for (uint32_t value : expected)
		{
			if (random.Next() != value) return Fail(F("seeded vector"));
		}
		const auto saved = random.GetState();
		const uint32_t next = random.Next();
		random.SetState(saved);
		if (random.Next() != next) return Fail(F("restore"));
		random.Seed(42, 54);
		if (random.Next() != expected[0]) return Fail(F("reseed"));
		random.SetState({ 0, 0 });
		if (random.Next() != 0 || random.GetState().State != 1 || random.GetState().Increment != 1)
		{
			return Fail(F("raw LoLa state"));
		}
		Serial.println(F("PASS pcg32"));
		return true;
	}

	RANDOM_NOINLINE uint32_t Next(Pcg32& random)
	{
		return random.Next();
	}

	void Run()
	{
		Serial.println(F("MicroPrimitive Random: unit tests and benchmark"));
		if (!Test())
		{
			Serial.println(F("FAIL self-test; benchmark aborted"));
			return;
		}
		Serial.println(F("PASS self-test"));
		Pcg32 random(42, 54);
		uint32_t sum = 0;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < Iterations; ++i)
		{
			RANDOM_BARRIER();
			sum += Next(random);
		}
		RANDOM_BARRIER();
		const uint32_t elapsed = micros() - start;
		ResultSink = sum;
		Serial.println(F("algorithm,iterations,total_us,result_sum_hex"));
		Serial.print(F("pcg32_next,"));
		Serial.print(Iterations);
		Serial.print(',');
		Serial.print(elapsed);
		Serial.print(',');
		Serial.println(ResultSink, HEX);
		Serial.println(F("DONE"));
	}
}

void setup()
{
	Serial.begin(115200);
	delay(2000);
	RandomUnitTest::Run();
}

void loop()
{
}
