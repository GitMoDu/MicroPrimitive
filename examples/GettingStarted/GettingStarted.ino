#include <Arduino.h>
#include <MicroPrimitive.h>

void setup()
{
	Serial.begin(115200);
	delay(2000);

	const uint8_t data[] = { 0x01, 0x02, 0x03 };
	const uint16_t checksum = MicroPrimitive::Checksum::Fletcher::Calculator16::Checksum(data, sizeof(data));
	Serial.print(F("Fletcher-16: 0x"));
	Serial.println(checksum, HEX);
}

void loop()
{
}
