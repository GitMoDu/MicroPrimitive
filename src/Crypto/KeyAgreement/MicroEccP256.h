#ifndef _MICRO_PRIMITIVE_CRYPTO_KEY_AGREEMENT_MICRO_ECC_P256_h
#define _MICRO_PRIMITIVE_CRYPTO_KEY_AGREEMENT_MICRO_ECC_P256_h

#include "MicroEccEcdh.h"

namespace MicroPrimitive
{
	namespace Crypto
	{
		namespace KeyAgreement
		{
			namespace P256
			{
				enum class StatusEnum : uint8_t { Ok, InvalidArgument, RandomSourceUnavailable, OperationFailed };

				class Ecdh : public Detail::Ecdh<StatusEnum, 32, uECC_secp256r1> {};
			}
		}
	}
}
#endif
