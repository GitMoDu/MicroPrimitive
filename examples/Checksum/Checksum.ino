#include <Arduino.h>
#include <MicroPrimitive.h>

void setup()
{
	Serial.begin(115200);
	delay(2000);

	using Fletcher16 = MicroPrimitive::Checksum::Fletcher::Calculator16;
	using Fletcher32 = MicroPrimitive::Checksum::Fletcher::Calculator32;
	const char message[] = "abc";
	Serial.print(F("Fletcher16: "));
	Serial.println(Fletcher16::Checksum(message, 3), HEX);
	Serial.print(F("Fletcher32: "));
	Serial.println(Fletcher32::Checksum(message, 3), HEX);

	Fletcher32 checksum;
	checksum.Update(message, 1);
	// The pending odd byte is retained across Update calls.
	checksum.Update(message + 1, 2);
	Serial.print(F("Streamed Fletcher32: "));
	Serial.println(checksum.Digest(), HEX);

	checksum.Reset();
	const char prefix[] = "prefix:";
	checksum.Update(prefix, sizeof(prefix) - 1);
	const auto seed = checksum.GetState();
	// The snapshot includes the pending byte. This is not a secure MAC.
	checksum.SetState(seed);
	checksum.Update(message, 3);
	Serial.print(F("Fletcher32 prefix:abc: "));
	Serial.println(checksum.Digest(), HEX);
}

void loop()
{
}
