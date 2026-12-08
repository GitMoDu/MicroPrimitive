#include <Arduino.h>
#include <MicroPrimitive.h>

void setup()
{
	Serial.begin(115200);
	delay(2000);
	MicroPrimitive::Random::Pcg::Generator32 random(42, 54);
	Serial.println(F("PCG32 deterministic sequence (not cryptographically secure):"));
	for (uint8_t i = 0; i < 6; ++i)
	{
		Serial.println(random.Next(), HEX);
	}
}

void loop()
{
}
