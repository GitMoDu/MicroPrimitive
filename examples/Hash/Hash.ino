#include <Arduino.h>
#include <MicroPrimitive.h>

void setup()
{
	Serial.begin(115200);
	delay(2000);

	using Jenkins8 = MicroPrimitive::Hash::Jenkins::Hasher8;
	using Jenkins16 = MicroPrimitive::Hash::Jenkins::Hasher16;
	using Jenkins32 = MicroPrimitive::Hash::Jenkins::Hasher32;
	using Jenkins8Fold16 = MicroPrimitive::Hash::Jenkins::Hasher8Fold16;
	using Jenkins8Fold32 = MicroPrimitive::Hash::Jenkins::Hasher8Fold32;
	using Jenkins16Fold32 = MicroPrimitive::Hash::Jenkins::Hasher16Fold32;
	using SeededXorShiftHash8 = MicroPrimitive::Hash::SeededXorShiftHash::Hasher8;
	using SeededXorShiftHash16 = MicroPrimitive::Hash::SeededXorShiftHash::Hasher16;
	using SeededXorShiftHash32 = MicroPrimitive::Hash::SeededXorShiftHash::Hasher32;
	using SeededXorShiftHash64 = MicroPrimitive::Hash::SeededXorShiftHash::Hasher64;
	const char message[] = "abc";
	Serial.print(F("Jenkins8: "));
	Serial.println(Jenkins8::Hash(message, 3), HEX);
	Serial.print(F("Jenkins16: "));
	Serial.println(Jenkins16::Hash(message, 3), HEX);
	Serial.print(F("Jenkins32: "));
	Serial.println(Jenkins32::Hash(message, 3), HEX);
	Serial.print(F("Jenkins8Fold16: "));
	Serial.println(Jenkins8Fold16::Hash(message, 3), HEX);
	Serial.print(F("Jenkins16Fold32: "));
	Serial.println(Jenkins16Fold32::Hash(message, 3), HEX);
	Serial.print(F("Jenkins8Fold32: "));
	Serial.println(Jenkins8Fold32::Hash(message, 3), HEX);

	Jenkins32 hasher;
	hasher.Update(message, 1);
	hasher.Update(message + 1, 2);
	Serial.print(F("Streamed Jenkins32: "));
	Serial.println(hasher.Digest(), HEX);

	hasher.Reset();
	const char prefix[] = "prefix:";
	hasher.Update(prefix, sizeof(prefix) - 1);
	const auto seed = hasher.GetState();
	// Restore this prefix before each message; this is not a secure MAC.
	hasher.SetState(seed);
	hasher.Update(message, 3);
	Serial.print(F("Jenkins32 prefix:abc: "));
	Serial.println(hasher.Digest(), HEX);

	SeededXorShiftHash8 hash8(0xf0);
	Serial.print(F("SeededXorShiftHash8: "));
	Serial.println(hash8.Hash(0x10), HEX);
	SeededXorShiftHash16 hash16(0xdef0);
	Serial.print(F("SeededXorShiftHash16: "));
	Serial.println(hash16.Hash(0x3210), HEX);
	SeededXorShiftHash32 hash32(0x9abcdef0UL);
	Serial.print(F("SeededXorShiftHash32: "));
	Serial.println(hash32.Hash(0x76543210UL), HEX);
	SeededXorShiftHash64 hash64(UINT64_C(0x123456789abcdef0));
	const uint64_t value64 = hash64.Hash(UINT64_C(0xfedcba9876543210));
	Serial.print(F("SeededXorShiftHash64 high/low: "));
	Serial.print(static_cast<uint32_t>(value64 >> 32), HEX);
	Serial.print('/');
	Serial.println(static_cast<uint32_t>(value64), HEX);
}

void loop()
{
}
