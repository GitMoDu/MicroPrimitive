#include <Arduino.h>
#include "P192.h"
#include "P256.h"

void setup()
{
	Serial.begin(115200);
	delay(5000);
	Serial.println(F("Starting ECC tests"));
	Serial.flush();
	const bool p192Ok = P192Test::Test();
	P192Test::Ecdh::SetRandomSource(nullptr);
	Serial.println(p192Ok ? F("PASS P-192 ECDH") : F("FAIL P-192 ECDH"));
	Serial.flush();
	const bool p256Ok = P256Test::Test();
	P256Test::Ecdh::SetRandomSource(nullptr);
	Serial.println(p256Ok ? F("PASS P-256 ECDH") : F("FAIL P-256 ECDH"));
	Serial.flush();
	if (!p192Ok || !p256Ok) return;
	Serial.println(F("algorithm,iterations,total_us"));
	Serial.flush();
	if (!P192Test::Benchmark()) { Serial.println(F("FAIL P-192 benchmark")); return; }
	if (!P256Test::Benchmark()) { Serial.println(F("FAIL P-256 benchmark")); return; }
	Serial.println(F("DONE"));
}

void loop() {}
