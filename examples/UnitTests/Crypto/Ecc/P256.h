#include <Arduino.h>
#include <MicroPrimitive.h>
#include <string.h>

namespace P256Test
{
	using Ecdh = MicroPrimitive::Crypto::KeyAgreement::P256::Ecdh;
	using Status = MicroPrimitive::Crypto::KeyAgreement::P256::StatusEnum;

	// Deterministic test data only; never use this as a cryptographic RNG.
	uint32_t randomState = 0x12345678;
	int TestRandom(uint8_t* output, unsigned size)
	{
		while (size--)
		{
			randomState ^= randomState << 13;
			randomState ^= randomState >> 17;
			randomState ^= randomState << 5;
			*output++ = static_cast<uint8_t>(randomState);
		}
		return 1;
	}

	int FailedRandom(uint8_t*, unsigned) { return 0; }

	bool Zero(const uint8_t* bytes, size_t size)
	{
		while (size--) if (*bytes++ != 0) return false;
		return true;
	}

	bool Test()
	{
		static const uint8_t publicTwo[64] = {
			0x7c,0xf2,0x7b,0x18,0x8d,0x03,0x4f,0x7e,0x8a,0x52,0x38,0x03,0x04,0xb5,0x1a,0xc3,
			0xc0,0x89,0x69,0xe2,0x77,0xf2,0x1b,0x35,0xa6,0x0b,0x48,0xfc,0x47,0x66,0x99,0x78,
			0x07,0x77,0x55,0x10,0xdb,0x8e,0xd0,0x40,0x29,0x3d,0x9a,0xc6,0x9f,0x74,0x30,0xdb,
			0xba,0x7d,0xad,0xe6,0x3c,0xe9,0x82,0x29,0x9e,0x04,0xb7,0x9d,0x22,0x78,0x73,0xd1
		};
		static const uint8_t sharedSix[32] = {
			0xb0,0x1a,0x17,0x2a,0x76,0xa4,0x60,0x2c,0x92,0xd3,0x24,0x2c,0xb8,0x97,0xdd,0xe3,
			0x02,0x4c,0x74,0x0d,0xeb,0xb2,0x15,0xb4,0xc6,0xb0,0xaa,0xe9,0x3c,0x22,0x91,0xa9
		};
		static const uint8_t order[32] = {
			0xff,0xff,0xff,0xff,0x00,0x00,0x00,0x00,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
			0xbc,0xe6,0xfa,0xad,0xa7,0x17,0x9e,0x84,0xf3,0xb9,0xca,0xc2,0xfc,0x63,0x25,0x51
		};
		uint8_t key[32] = {};
		uint8_t publicKey[64];
		uint8_t generatedKey[32];
		uint8_t generatedPublic[64];
		uint8_t secret[32];
		uint8_t secondSecret[32];
		key[31] = 2;

		Ecdh::SetRandomSource(nullptr);
		if (Ecdh::ComputePublicKey(key, publicKey) != Status::RandomSourceUnavailable ||
			Ecdh::GenerateKeyPair(nullptr, key) != Status::InvalidArgument) return false;
		Ecdh::SetRandomSource(TestRandom);
		if (Ecdh::ComputePublicKey(key, publicKey) != Status::Ok || memcmp(publicKey, publicTwo, 64) != 0) return false;
		key[31] = 3;
		if (Ecdh::ComputeSharedSecret(key, publicTwo, secret) != Status::Ok || memcmp(secret, sharedSix, 32) != 0) return false;
		memset(key, 0, sizeof(key));
		memset(secret, 0xa5, sizeof(secret));
		if (Ecdh::ComputeSharedSecret(key, publicTwo, secret) != Status::OperationFailed || !Zero(secret, sizeof(secret))) return false;
		memcpy(key, order, sizeof(key));
		if (Ecdh::ComputeSharedSecret(key, publicTwo, secret) != Status::OperationFailed || !Zero(secret, sizeof(secret))) return false;
		memset(key, 0, sizeof(key));
		key[31] = 2;
		memset(publicKey, 0, sizeof(publicKey));
		memset(secret, 0xa5, sizeof(secret));
		if (Ecdh::ComputeSharedSecret(key, publicKey, secret) != Status::OperationFailed || !Zero(secret, sizeof(secret))) return false;
		Ecdh::SetRandomSource(FailedRandom);
		memset(generatedKey, 0xa5, sizeof(generatedKey));
		memset(generatedPublic, 0xa5, sizeof(generatedPublic));
		if (Ecdh::GenerateKeyPair(generatedPublic, generatedKey) != Status::OperationFailed ||
			!Zero(generatedPublic, sizeof(generatedPublic)) || !Zero(generatedKey, sizeof(generatedKey))) return false;
		memset(publicKey, 0xa5, sizeof(publicKey));
		memset(secret, 0xa5, sizeof(secret));
		if (Ecdh::ComputePublicKey(key, publicKey) != Status::OperationFailed || !Zero(publicKey, sizeof(publicKey)) ||
			Ecdh::ComputeSharedSecret(key, publicTwo, secret) != Status::OperationFailed || !Zero(secret, sizeof(secret))) return false;
		Ecdh::SetRandomSource(TestRandom);
		if (Ecdh::GenerateKeyPair(generatedPublic, generatedKey) != Status::Ok ||
			Ecdh::ComputeSharedSecret(key, generatedPublic, secret) != Status::Ok ||
			Ecdh::ComputeSharedSecret(generatedKey, publicTwo, secondSecret) != Status::Ok ||
			memcmp(secret, secondSecret, sizeof(secret)) != 0) return false;
		Ecdh::SetRandomSource(nullptr);
		return true;
	}

	bool Benchmark()
	{
		const uint16_t iterations = 4;
		uint8_t key[Ecdh::PrivateKeySize];
		uint8_t publicKey[Ecdh::PublicKeySize];
		uint8_t peer[Ecdh::PublicKeySize];
		uint8_t secret[Ecdh::SharedSecretSize];
		uint32_t keygenUs = 0, publicUs = 0, sharedUs = 0, sum = 0;
		struct ResetRandom { ~ResetRandom() { Ecdh::SetRandomSource(nullptr); } } resetRandom;
		randomState = 0x12345678;
		Ecdh::SetRandomSource(TestRandom);
		for (uint16_t i = 0; i < iterations; ++i)
		{
			uint32_t start = micros();
			if (Ecdh::GenerateKeyPair(peer, key) != Status::Ok) return false;
			keygenUs += micros() - start;
			start = micros();
			if (Ecdh::ComputePublicKey(key, publicKey) != Status::Ok) return false;
			publicUs += micros() - start;
			if (memcmp(peer, publicKey, sizeof(peer)) != 0) return false;
			start = micros();
			if (Ecdh::ComputeSharedSecret(key, peer, secret) != Status::Ok) return false;
			sharedUs += micros() - start;
			sum += peer[0] + publicKey[0] + secret[0];
		}
		Ecdh::SetRandomSource(nullptr);
		Serial.print(F("p256_keygen,")); Serial.print(iterations); Serial.print(','); Serial.println(keygenUs);
		Serial.print(F("p256_public_key,")); Serial.print(iterations); Serial.print(','); Serial.println(publicUs);
		Serial.print(F("p256_shared_secret,")); Serial.print(iterations); Serial.print(','); Serial.println(sharedUs);
		Serial.print(F("p256_result_sum,")); Serial.println(sum);
		return true;
	}
}
