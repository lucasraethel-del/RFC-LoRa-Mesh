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
constexpr uint8_t BRIDGE_ID = 1, NODE_ID = 3;
constexpr uint8_t LOCAL_ID = BRIDGE_ID;
constexpr uint8_t PRG_PIN=0;
constexpr uint32_t PAIRING_MS=120000;
