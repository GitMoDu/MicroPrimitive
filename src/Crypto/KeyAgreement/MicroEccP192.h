#ifndef _MICRO_PRIMITIVE_CRYPTO_KEY_AGREEMENT_MICRO_ECC_P192_h
#define _MICRO_PRIMITIVE_CRYPTO_KEY_AGREEMENT_MICRO_ECC_P192_h

#include "MicroEccEcdh.h"

namespace MicroPrimitive
{
	namespace Crypto
	{
		namespace KeyAgreement
		{
			namespace P192
			{
				enum class StatusEnum : uint8_t { Ok, InvalidArgument, RandomSourceUnavailable, OperationFailed };

				class Ecdh : public Detail::Ecdh<StatusEnum, 24, uECC_secp192r1> {};
			}
		}
	}
}
#endif
