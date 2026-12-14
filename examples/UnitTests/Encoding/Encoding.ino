#include <Arduino.h>
#include <MicroPrimitive.h>
#include <string.h>

#if defined(__GNUC__)
#define ENCODING_NOINLINE __attribute__((noinline))
#define ENCODING_BARRIER() asm volatile("" ::: "memory")
#elif defined(_MSC_VER)
#include <intrin.h>
#define ENCODING_NOINLINE __declspec(noinline)
#define ENCODING_BARRIER() _ReadWriteBarrier()
#else
#error This benchmark requires a supported compiler memory barrier.
#endif

#include "Cobs.h"
#include "Uleb128.h"
#include "Sleb128.h"

namespace EncodingUnitTest
{
	void Run()
	{
		Serial.println(F("MicroPrimitive Encoding: unit tests and benchmark"));
		if (!CobsUnitTest::Test() || !UnsignedVarintUnitTest::Test() || !SignedVarintUnitTest::Test())
		{
			Serial.println(F("FAIL self-test; benchmark aborted"));
			return;
		}
		Serial.println(F("PASS self-test"));
		Serial.println(F("algorithm,bytes,iterations,total_us,result_sum_hex"));
		if (!CobsUnitTest::Benchmark() || !UnsignedVarintUnitTest::Benchmark() || !SignedVarintUnitTest::Benchmark()) return;
		Serial.println(F("DONE"));
	}
}

void setup()
{
	Serial.begin(115200);
	delay(2000);
	EncodingUnitTest::Run();
}

void loop()
{
}
