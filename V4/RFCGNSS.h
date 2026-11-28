
#pragma once
#include <Arduino.h>
#include <TinyGPS++.h>

// Standard Heltec V4 (R2), not V4-R8
namespace rfcgnss {
  inline TinyGPSPlus& gps() {
    static TinyGPSPlus instance;
    return instance;
  }

  inline HardwareSerial& port() {
    static HardwareSerial instance(1);
    return instance;
  }

  inline void begin() {
    // Enable GNSS power
    pinMode(34, OUTPUT);
    digitalWrite(34, LOW);

    // Release reset and keep receiver awake
    pinMode(42, OUTPUT);
    digitalWrite(42, HIGH);
    pinMode(40, OUTPUT);
    digitalWrite(40, HIGH);

    port().setRxBufferSize(1024);
    port().begin(9600, SERIAL_8N1, 39, 38);
  }

  inline void poll(uint8_t bridgeId) {
    while (port().available()) {
      gps().encode((char)port().read());
    }

    static uint32_t lastReport = 0;
    uint32_t now = millis();

    if (now - lastReport < 10000) return;
    lastReport = now;

    bool valid = gps().location.isValid()
              && gps().location.age() < 5000;

    Serial.printf(
      "{\"type\":\"gnss\",\"node_id\":%u,\"fix\":%s",
      bridgeId, valid ? "true" : "false"
    );

    if (valid) {
      Serial.printf(
        ",\"lat\":%.7f,\"lon\":%.7f",
        gps().location.lat(),
        gps().location.lng()
      );
    }

    if (gps().satellites.isValid()) {
      Serial.printf(",\"satellites\":%lu",
        (unsigned long)gps().satellites.value());
    }

    if (gps().hdop.isValid()) {
      Serial.printf(",\"hdop\":%.2f",
        gps().hdop.hdop());
    }

    if (valid && gps().altitude.isValid()
        && gps().altitude.age() < 5000) {
      Serial.printf(",\"altitude_m\":%.1f",
        gps().altitude.meters());
    }

    Serial.println("}");
  }
}

inline void beginGnss() {
  rfcgnss::begin();
}

inline void pollGnss(uint8_t bridgeId) {
  rfcgnss::poll(bridgeId);
}
