#include <Arduino.h>
#include <MicroPrimitive.h>

void setup()
{
	Serial.begin(115200);
	delay(5000);

	using Cobs = MicroPrimitive::Encoding::Cobs::Codec;
	const uint8_t message[] = { 0x11, 0, 0x22, 0 };
	uint8_t encoded[sizeof(message) + 1];
	const auto result = Cobs::Encode(message, sizeof(message), encoded, sizeof(encoded));
	if (!result.IsSuccess())
	{
		Serial.print(F("COBS encode error: "));
		Serial.println(static_cast<uint8_t>(result.Code));
		return;
	}
	Serial.print(F("COBS encoded hex: "));
	for (size_t i = 0; i < result.Length; ++i)
	{
		Serial.print(encoded[i], HEX);
		Serial.print(' ');
	}
	Serial.println(F(""));
	// Send a zero delimiter separately when using this packet on a byte stream.

	uint8_t decoded[sizeof(message)];
	const auto restored = Cobs::Decode(encoded, result.Length, decoded, sizeof(decoded));
	if (!restored.IsSuccess())
	{
		Serial.print(F("COBS decode error: "));
		Serial.println(static_cast<uint8_t>(restored.Code));
		return;
	}
	Serial.print(F("Decoded hex: "));
	for (size_t i = 0; i < restored.Length; ++i)
	{
		Serial.print(decoded[i], HEX);
		Serial.print(' ');
	}
	Serial.println(F(""));

	using Varint = MicroPrimitive::Encoding::Uleb128::Codec<uint32_t>;
	uint8_t varint[Varint::MaxEncodedSize];
	const auto number = Varint::Encode(624485, varint, sizeof(varint));
	if (!number.IsSuccess())
	{
		Serial.println(F("ULEB128 encode error"));
		return;
	}
	Serial.print(F("ULEB128 encoded hex: "));
	for (size_t i = 0; i < number.Length; ++i)
	{
		Serial.print(varint[i], HEX);
		Serial.print(' ');
	}
	Serial.println(F(""));
	const auto value = Varint::Decode(varint, number.Length);
	if (!value.IsSuccess())
	{
		Serial.println(F("ULEB128 decode error"));
		return;
	}
	Serial.print(F("ULEB128 decoded: "));
	Serial.println(value.Value);
}

void loop()
{
}
