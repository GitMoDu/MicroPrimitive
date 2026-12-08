#include <Arduino.h>
#include <MicroPrimitive.h>

void setup()
{
	Serial.begin(115200);
	delay(2000);

	using Crc8Autosar = MicroPrimitive::Crc::Crc8Autosar::Calculator;
	using Crc16Ibm3740 = MicroPrimitive::Crc::Crc16Ibm3740::Calculator;
	using Crc16T10Dif = MicroPrimitive::Crc::Crc16T10Dif::Calculator;
	using Crc32C = MicroPrimitive::Crc::Crc32C::Calculator;
	using Crc64Ecma182 = MicroPrimitive::Crc::Crc64Ecma182::Calculator;
	const char message[] = "123456789";
	Serial.print(F("CRC8 AUTOSAR: "));
	Serial.println(Crc8Autosar::Checksum(message, 9), HEX);
	Serial.print(F("CRC16 IBM3740: "));
	Serial.println(Crc16Ibm3740::Checksum(message, 9), HEX);
	Serial.print(F("CRC16 T10-DIF: "));
	Serial.println(Crc16T10Dif::Checksum(message, 9), HEX);
	Serial.print(F("CRC32C: "));
	Serial.println(Crc32C::Checksum(message, 9), HEX);
	Serial.print(F("CRC64 ECMA182: "));
	const uint64_t value = Crc64Ecma182::Checksum(message, 9);
	// Arduino Print has no portable uint64_t overload.
	for (int8_t shift = 60; shift >= 0; shift -= 4)
	{
		const uint8_t digit = static_cast<uint8_t>((value >> shift) & 0x0f);
		Serial.print(static_cast<char>(digit < 10 ? '0' + digit : 'A' + digit - 10));
	}
	Serial.println(F(""));

	Crc32C crc;
	crc.Update(message, 4);
	crc.Update(message + 4, 5);
	Serial.print(F("Streamed CRC32C: "));
	Serial.println(crc.Digest(), HEX);

	crc.Reset();
	const char prefix[] = "prefix:";
	crc.Update(prefix, sizeof(prefix) - 1);
	const auto seed = crc.GetState();
	// Restore the register before final XOR; this is not a secure MAC.
	crc.SetState(seed);
	crc.Update(message, 9);
	Serial.print(F("CRC32C prefix:123456789: "));
	Serial.println(crc.Digest(), HEX);
}

void loop()
{
}
