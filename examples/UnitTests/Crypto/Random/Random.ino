#include <Arduino.h>
#include <MicroPrimitive.h>
#include <string.h>

namespace RandomUnitTest
{
	using Generator = MicroPrimitive::Crypto::Random::Xoodyak::Generator;
	using Status = MicroPrimitive::Crypto::Random::Xoodyak::StatusEnum;

	bool Test()
	{
		Generator generator;
		uint8_t seed[32];
		uint8_t output[16];
		uint8_t first[16];
		uint8_t partial[17];
		for (size_t i = 0; i < sizeof(seed); ++i) seed[i] = static_cast<uint8_t>(i);
		if (generator.Generate(output, sizeof(output)) != Status::NotInitialized ||
			generator.Reseed(seed, sizeof(seed)) != Status::NotInitialized ||
			generator.Seed(nullptr, sizeof(seed)) != Status::InvalidArgument ||
			generator.Seed(seed, 0) != Status::InvalidArgument) return false;

		const Status seeded = generator.Seed(seed, sizeof(seed));
		if (seeded != Status::Ok && seeded != Status::OkWithoutSystemEntropy) return false;
		Serial.println(seeded == Status::Ok ? F("System entropy available") : F("System entropy unavailable"));
		if (generator.Generate(nullptr, 1) != Status::InvalidArgument ||
			generator.Generate(nullptr, 0) != Status::Ok ||
			generator.Generate(first, sizeof(first)) != Status::Ok ||
			generator.Generate(output, sizeof(output)) != Status::Ok ||
			memcmp(first, output, sizeof(output)) == 0 ||
			generator.Generate(partial, 1) != Status::Ok ||
			generator.Generate(partial, 15) != Status::Ok ||
			generator.Generate(partial, 16) != Status::Ok ||
			generator.Generate(partial, 17) != Status::Ok) return false;

		Serial.println(F("Testing reseed boundary"));
		Serial.flush();
		for (size_t i = 7; i < Generator::ReseedInterval / sizeof(output) - 1; ++i)
		{
			if (generator.Generate(output, sizeof(output)) != Status::Ok) return false;
		}
		memset(partial, 0xa5, sizeof(partial));
		if (generator.Generate(partial, sizeof(partial)) != Status::ReseedRequired) return false;
		for (uint8_t byte : partial) if (byte != 0xa5) return false;
		if (generator.Generate(output, sizeof(output)) != Status::Ok ||
			generator.Generate(nullptr, 0) != Status::Ok) return false;
		memset(output, 0xa5, sizeof(output));
		if (generator.Generate(output, 1) != Status::ReseedRequired) return false;
		for (uint8_t byte : output) if (byte != 0xa5) return false;
		if (generator.Reseed(nullptr, 1) != Status::InvalidArgument ||
			generator.Generate(output, 1) != Status::ReseedRequired ||
			generator.Reseed(seed, sizeof(seed)) != Status::Ok ||
			generator.Generate(output, sizeof(output)) != Status::Ok) return false;
		generator.Clear();
		return generator.Generate(output, sizeof(output)) == Status::NotInitialized;
	}

	bool Benchmark()
	{
		const uint16_t iterations = 32;
		uint8_t seed[32]{};
		uint8_t output[16];
		uint32_t sum = 0;
		Generator generator;
		const Status seeded = generator.Seed(seed, sizeof(seed));
		if (seeded != Status::Ok && seeded != Status::OkWithoutSystemEntropy) return false;
		const uint32_t start = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			if (generator.Generate(output, sizeof(output)) != Status::Ok) return false;
			sum += output[0];
		}
		const uint32_t elapsed = micros() - start;
		Serial.println(F("algorithm,iterations,total_us"));
		Serial.print(F("xoodyak_prng_generate_16_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(elapsed);
		Serial.print(F("result_sum,")); Serial.println(sum);
		return true;
	}
}

void setup()
{
	Serial.begin(115200);
	delay(5000);
	Serial.println(F("Starting Xoodoo SpongePRNG tests"));
	Serial.flush();
	if (!RandomUnitTest::Test()) { Serial.println(F("FAIL Xoodoo SpongePRNG")); return; }
	Serial.println(F("PASS Xoodoo SpongePRNG"));
	if (!RandomUnitTest::Benchmark()) Serial.println(F("FAIL benchmark"));
	else Serial.println(F("DONE"));
}

void loop()
{
}
