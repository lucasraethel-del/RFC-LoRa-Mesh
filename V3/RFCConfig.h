// RFCConfig.h
// Zentrale Hardware- und Funkkonfiguration. Funkparameter müssen auf allen Geräten passen.
// Bridge-ID 1 und reguläre Node-IDs 3 bis 254 bleiben reserviert wie bisher.

#pragma once
#include <Arduino.h>

constexpr uint32_t RF_FREQUENCY_HZ = 868100000;
constexpr uint32_t RF_BANDWIDTH_HZ = 125000;
constexpr uint8_t RF_SF = 7, RF_CR = 5;
constexpr int8_t RF_POWER_DBM = 0;
// low-power bench test
constexpr uint8_t BRIDGE_ID = 1;
#define LOCAL_ID NODE_ID
constexpr uint8_t PRG_PIN=0;
constexpr uint32_t PAIRING_MS=120000;

// Weiße Benutzer-LED der Heltec WiFi LoRa 32 V3, HIGH = an.
// Quelle: offizielle ESP32-Boarddefinition heltec_wifi_lora_32_V3 (LED_BUILTIN=35).
constexpr uint8_t MESSAGE_LED_PIN = 35;
constexpr uint8_t PENDING_LED_DUTY = 24;  // PWM von 0 bis 255
