#ifndef _MICRO_PRIMITIVE_CRYPTO_KEY_AGREEMENT_MICRO_ECC_ECDH_h
#define _MICRO_PRIMITIVE_CRYPTO_KEY_AGREEMENT_MICRO_ECC_ECDH_h

#include <stddef.h>
#include <stdint.h>
#include "../../Vendor/micro-ecc/uECC.h"

namespace MicroPrimitive
{
	namespace Crypto
	{
		namespace KeyAgreement
		{
			namespace Detail
			{
				template<typename Status, size_t KeySize, uECC_Curve (*Curve)()>
				class Ecdh
				{
				private:
					static void ClearBytes(uint8_t* data, size_t length)
					{
						volatile uint8_t* bytes = data;
						while (length--) *bytes++ = 0;
					}

				public:
					static constexpr size_t PrivateKeySize = KeySize;
					static constexpr size_t PublicKeySize = KeySize * 2;
					static constexpr size_t SharedSecretSize = KeySize;
					using RandomSource = uECC_RNG_Function;

					static void SetRandomSource(RandomSource source) { uECC_set_rng(source); }

					static Status GenerateKeyPair(uint8_t* publicKey, uint8_t* privateKey)
					{
						if (!publicKey || !privateKey) return Status::InvalidArgument;
						if (!uECC_get_rng()) return Status::RandomSourceUnavailable;
						if (!uECC_make_key(publicKey, privateKey, Curve()))
						{
							ClearBytes(publicKey, PublicKeySize);
							ClearBytes(privateKey, PrivateKeySize);
							return Status::OperationFailed;
						}
						return Status::Ok;
					}

					static Status ComputePublicKey(const uint8_t* privateKey, uint8_t* publicKey)
					{
						if (!privateKey || !publicKey) return Status::InvalidArgument;
						if (!uECC_get_rng()) return Status::RandomSourceUnavailable;
						if (!uECC_compute_public_key(privateKey, publicKey, Curve()))
						{
							ClearBytes(publicKey, PublicKeySize);
							return Status::OperationFailed;
						}
						return Status::Ok;
					}

					static Status ComputeSharedSecret(const uint8_t* privateKey, const uint8_t* peerPublicKey, uint8_t* secret)
					{
						if (!privateKey || !peerPublicKey || !secret) return Status::InvalidArgument;
						if (!uECC_get_rng()) return Status::RandomSourceUnavailable;
						uint8_t checkedPublicKey[PublicKeySize];
						if (!uECC_compute_public_key(privateKey, checkedPublicKey, Curve()) ||
							!uECC_shared_secret(peerPublicKey, privateKey, secret, Curve()))
						{
							ClearBytes(secret, SharedSecretSize);
							return Status::OperationFailed;
						}
						return Status::Ok;
					}
				};
			}
		}
	}
}
#endif
