#include <Arduino.h>
#include <MicroPrimitive.h>
#include <string.h>

namespace KeyedUnitTest
{
	using Calculator = MicroPrimitive::Crypto::Mac::Xoodyak::Hmac::Calculator;
	using MacStatus = MicroPrimitive::Crypto::Mac::Xoodyak::Hmac::StatusEnum;
	using Deriver = MicroPrimitive::Crypto::Kdf::Xoodyak::Hkdf::Deriver;
	using KdfStatus = MicroPrimitive::Crypto::Kdf::Xoodyak::Hkdf::StatusEnum;

	bool MatchesHex(const uint8_t* bytes, size_t length, const char* hex)
	{
		for (size_t i = 0; i < length; ++i)
		{
			const char high = hex[i * 2];
			const char low = hex[i * 2 + 1];
			const uint8_t value = static_cast<uint8_t>(((high <= '9' ? high - '0' : high - 'a' + 10) << 4) |
				(low <= '9' ? low - '0' : low - 'a' + 10));
			if (bytes[i] != value) return false;
		}
		return true;
	}

	bool Test()
	{
		// Independently constructed HMAC/HKDF vectors; input bytes are 00, 01, ...
		const size_t lengths[] = { 0, 32, 33, 64, 65 };
		const char* hmac[] = {
			"3b19d2275d2c586f44513ad4f2e8523deefc511a021f8f506d91386b2d894d15",
			"67c389216320a3456923d223d4992a033dcfdf2477efcdb9fe17ebbb52a4c7d2",
			"2bf5d62f7887f0582a347133213f1594c80e4c112b846ed5a6f63b0b23d1c4ab",
			"9370f5a3eccbf70922ee1cb9307d80517b71aad8a1ea23d1859e0ab8e3baadd9",
			"700a245a0ac7f3d596964c23bcd8b654613b7baed958dbfe7530e33f791a362b"
		};
		const char* hkdf[] = {
			"bf9f3ad6473b1c3b28c7459bdfc8428193627a1a72e06867623fc5894ad1c06f57e48c8299bc0b93a46e",
			"5ebacece8c7a3fc87414d1081a69d043e90355b6bd41918c2da06c89b4a787c1f486f1b47f2a4d56b4a7",
			"21841acfe49157ed33a15ae6f969957df9b487ea16b9e1dcf1d794870a8f2b909676d7de9a4ebf8baa22",
			"15fabfd0bf2f16db8211353bdc533bb572deff0cae3e9ed90a5a745ba25768a4a861e1c6bdfab24c010e",
			"383993a8fac63ccd7d656ba71931cac5531e64272cace380d2227c920c76e85efe5a4bbab1fd6c934239"
		};
		uint8_t input[65];
		uint8_t output[42];
		for (size_t i = 0; i < sizeof(input); ++i) input[i] = static_cast<uint8_t>(i);
		Calculator mac;
		if (mac.Update(nullptr, 0) != MacStatus::NotInitialized || mac.Digest(output, 4) != MacStatus::NotInitialized ||
			mac.Reset(nullptr, 1) != MacStatus::InvalidArgument) return false;
		for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i)
		{
			Serial.print(F("Testing key/salt length "));
			Serial.println(lengths[i]);
			Serial.flush();
			if (mac.Reset(input, lengths[i]) != MacStatus::Ok ||
				mac.Update(input, 7) != MacStatus::Ok || mac.Update(nullptr, 0) != MacStatus::Ok ||
				mac.Update(input + 7, 10) != MacStatus::Ok || mac.Digest(output, 32) != MacStatus::Ok ||
				!MatchesHex(output, 32, hmac[i]) || mac.Verify(output, 32) != MacStatus::Ok ||
				mac.Verify(output, 4) != MacStatus::Ok) return false;
			output[0] ^= 1;
			if (mac.Verify(output, 4) != MacStatus::Mismatch) return false;
			output[0] ^= 1;
			output[3] ^= 1;
			if (mac.Verify(output, 4) != MacStatus::Mismatch) return false;
			if (mac.Digest(output, 4) != MacStatus::Ok || !MatchesHex(output, 4, hmac[i])) return false;
			if (Deriver::Derive(input, 22, input, lengths[i], input, 10, output, sizeof(output)) != KdfStatus::Ok ||
				!MatchesHex(output, sizeof(output), hkdf[i])) return false;
		}
		mac.Clear();
		if (mac.Verify(output, 4) != MacStatus::NotInitialized || mac.Reset(input, 1) != MacStatus::Ok ||
			mac.Update(nullptr, 1) != MacStatus::InvalidArgument || mac.Digest(output, 0) != MacStatus::InvalidArgument ||
			mac.Digest(output, 33) != MacStatus::InvalidArgument || mac.Verify(nullptr, 4) != MacStatus::InvalidArgument) return false;
		memset(output, 0xa5, sizeof(output));
		if (Deriver::Derive(input, 22, nullptr, 1, nullptr, 0, output, 1) != KdfStatus::InvalidArgument ||
			Deriver::Derive(input, 22, nullptr, 0, nullptr, 0, output, Deriver::MaxOutputSize + 1) != KdfStatus::OutputTooLarge ||
			output[0] != 0xa5 || Deriver::Derive(nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0) != KdfStatus::Ok) return false;
		return true;
	}

	bool Benchmark()
	{
		const uint16_t iterations = 32;
		uint8_t key[32]{};
		uint8_t message[16]{};
		uint8_t output[32];
		uint32_t sum = 0;
		Calculator mac;
		const uint32_t macStart = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			if (mac.Reset(key, sizeof(key)) != MacStatus::Ok || mac.Update(message, sizeof(message)) != MacStatus::Ok ||
				mac.Digest(output, sizeof(output)) != MacStatus::Ok) return false;
			sum += output[0];
		}
		const uint32_t macElapsed = micros() - macStart;
		const uint32_t kdfStart = micros();
		for (uint16_t i = 0; i < iterations; ++i)
		{
			message[0] = static_cast<uint8_t>(i);
			if (Deriver::Derive(key, sizeof(key), nullptr, 0, message, sizeof(message), output, sizeof(output)) != KdfStatus::Ok) return false;
			sum += output[0];
		}
		const uint32_t kdfElapsed = micros() - kdfStart;
		Serial.println(F("algorithm,iterations,total_us"));
		Serial.print(F("xoodyak_hmac_16_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(macElapsed);
		Serial.print(F("xoodyak_hkdf_32_bytes,")); Serial.print(iterations); Serial.print(','); Serial.println(kdfElapsed);
		Serial.print(F("result_sum,")); Serial.println(sum);
		return true;
	}
}

void setup()
{
	Serial.begin(115200);
	delay(5000);
	Serial.println(F("Starting Xoodyak HMAC and HKDF tests"));
	Serial.flush();
	if (!KeyedUnitTest::Test())
	{
		Serial.println(F("FAIL Xoodyak HMAC or HKDF"));
		return;
	}
	Serial.println(F("PASS Xoodyak HMAC and HKDF"));
	if (!KeyedUnitTest::Benchmark()) Serial.println(F("FAIL benchmark"));
	else Serial.println(F("DONE"));
}

void loop()
{
}
