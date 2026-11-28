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
#include "RFCBroadcastState.h"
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
extern char inputLine[384];
extern size_t inputLength;
extern bool inputInvalid;
extern uint32_t sequenceId, sentAt, pairingEpoch, screenAt;
extern bool messageQueued, waitingAck;
extern rfc::Packet pending;
extern uint8_t lastPaired;
struct Assignment {
  bool used=false;
  rfc::Packet packet;
  uint32_t expires=0, epoch=0;
};
extern Assignment assignments[8];

extern rfc::BroadcastState broadcastJob;
