#include <Arduino.h>
#include <MicroPrimitive.h>

void PrintBytes(const __FlashStringHelper* label, const uint8_t* bytes, size_t length)
{
	Serial.print(label);
	for (size_t i = 0; i < length; ++i)
	{
		Serial.print(bytes[i], HEX);
		Serial.print(' ');
	}
	Serial.println(F(""));
}

template<typename Codec>
bool Show(const __FlashStringHelper* label, const uint8_t* message, size_t length)
{
	uint8_t encoded[8];
	const auto result = Codec::Encode(message, length, encoded, sizeof(encoded));
	if (!result.IsSuccess())
	{
		Serial.print(F("Line coding encode error: "));
		Serial.println(static_cast<uint8_t>(result.Code));
		return false;
	}
	PrintBytes(label, encoded, result.Length);
	uint8_t restored[4];
	const auto decoded = Codec::Decode(encoded, result.Length, restored, sizeof(restored));
	if (!decoded.IsSuccess())
	{
		Serial.print(F("Line coding decode error: "));
		Serial.println(static_cast<uint8_t>(decoded.Code));
		return false;
	}
	PrintBytes(F("Decoded hex: "), restored, decoded.Length);
	return true;
}

void setup()
{
	Serial.begin(115200);
	delay(2000);
	const uint8_t message[] = { 0xa6, 0x3c };
	PrintBytes(F("Payload hex: "), message, sizeof(message));
	if (!Show<MicroPrimitive::LineCoding::Manchester::Codec<>>(F("Manchester (0=01, 1=10) hex: "), message, sizeof(message))) return;
	if (!Show<MicroPrimitive::LineCoding::Manchester::Codec<true>>(F("Manchester reversed hex: "), message, sizeof(message))) return;
	if (!Show<MicroPrimitive::LineCoding::FourBFiveB::Codec<>>(F("4B/5B packed hex: "), message, sizeof(message))) return;
	Serial.println(F("MSB first; 4B/5B final byte has zero low padding bits. No GPIO timing is performed."));
}

void loop()
{
}
