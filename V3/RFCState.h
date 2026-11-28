// RFCState.h
// Deklariert gemeinsam genutzte Hardwareobjekte und Laufzeitzustände mit extern.
// Die tatsächlichen Variablen werden genau einmal in RFCState.cpp angelegt.

#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <RadioLib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <esp_system.h>
#include <Preferences.h>
#include "RFCConfig.h"
#include "RFCProtocol.h"
#include "RFCButton.h"

extern SX1262 radio;
extern uint8_t activeTxDbm;
extern Adafruit_SSD1306 oled;
extern bool oledReady, radioReady;
extern volatile bool receivedFlag;
extern uint32_t sessionId, lastHeartbeat, nextTxAt, displayedCount;
extern bool txCooling;
extern RFCButton prg;
extern bool pairing;
extern uint32_t pairingUntil;
extern rfc::Seen seen;
extern char inputLine[192];
extern size_t inputLength;
extern bool inputInvalid;
extern uint8_t NODE_ID;
extern Preferences prefs;
extern char nodeName[rfc::MAX_NODE_NAME + 1];
extern bool prefsReady, registered, confirmQueued, hasStoredId;
extern uint8_t deviceUid[6];
extern char deviceText[13];
extern uint32_t joinAt, joinId;
