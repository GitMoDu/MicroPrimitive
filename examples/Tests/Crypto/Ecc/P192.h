#include <Arduino.h>
#include <MicroPrimitive.h>
#include <string.h>

namespace P192Test
{
	using Ecdh = MicroPrimitive::Crypto::KeyAgreement::P192::Ecdh;
	using Status = MicroPrimitive::Crypto::KeyAgreement::P192::StatusEnum;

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
		static const uint8_t publicTwo[48] = {
			0xda,0xfe,0xbf,0x58,0x28,0x78,0x3f,0x2a,0xd3,0x55,0x34,0x63,0x15,0x88,0xa3,0xf6,
			0x29,0xa7,0x0f,0xb1,0x69,0x82,0xa8,0x88,0xdd,0x6b,0xda,0x0d,0x99,0x3d,0xa0,0xfa,
			0x46,0xb2,0x7b,0xbc,0x14,0x1b,0x86,0x8f,0x59,0x33,0x1a,0xfa,0x5c,0x7e,0x93,0xab
		};
		static const uint8_t sharedSix[24] = {
			0xa3,0x7a,0xbc,0x6c,0x43,0x1f,0x9a,0xc3,0x98,0xbf,0x5b,0xd1,0xaa,0x66,0x78,0x32,
			0x0a,0xce,0x8e,0xcb,0x93,0xd2,0x3f,0x2a
		};
		static const uint8_t order[24] = {
			0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
			0x99,0xde,0xf8,0x36,0x14,0x6b,0xc9,0xb1,0xb4,0xd2,0x28,0x31
		};
		uint8_t key[24] = {};
		uint8_t publicKey[48];
		uint8_t generatedKey[24];
		uint8_t generatedPublic[48];
		uint8_t secret[24];
		uint8_t secondSecret[24];
		key[23] = 2;

		Ecdh::SetRandomSource(nullptr);
		if (Ecdh::ComputePublicKey(key, publicKey) != Status::RandomSourceUnavailable ||
			Ecdh::GenerateKeyPair(nullptr, key) != Status::InvalidArgument) return false;
		Ecdh::SetRandomSource(TestRandom);
		if (Ecdh::ComputePublicKey(key, publicKey) != Status::Ok || memcmp(publicKey, publicTwo, 48) != 0) return false;
		key[23] = 3;
		if (Ecdh::ComputeSharedSecret(key, publicTwo, secret) != Status::Ok || memcmp(secret, sharedSix, 24) != 0) return false;
		memset(key, 0, sizeof(key));
		memset(secret, 0xa5, sizeof(secret));
		if (Ecdh::ComputeSharedSecret(key, publicTwo, secret) != Status::OperationFailed || !Zero(secret, sizeof(secret))) return false;
		memcpy(key, order, sizeof(key));
		if (Ecdh::ComputeSharedSecret(key, publicTwo, secret) != Status::OperationFailed || !Zero(secret, sizeof(secret))) return false;
		memset(key, 0, sizeof(key));
		key[23] = 2;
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
		Serial.print(F("p192_keygen,")); Serial.print(iterations); Serial.print(','); Serial.println(keygenUs);
		Serial.print(F("p192_public_key,")); Serial.print(iterations); Serial.print(','); Serial.println(publicUs);
		Serial.print(F("p192_shared_secret,")); Serial.print(iterations); Serial.print(','); Serial.println(sharedUs);
		Serial.print(F("p192_result_sum,")); Serial.println(sum);
		return true;
	}
}
