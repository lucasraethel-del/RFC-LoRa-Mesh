// RFCState.cpp
// Legt die in RFCState.h angekündigten Variablen genau einmal an.
// Ein Neustart setzt RAM-Zustände zurück; Preferences speichert die Node-ID separat.

#include "RFCState.h"

// Identical RF parameters on BOTH boards. Only 868-MHz hardware.
uint8_t NODE_ID = 0;
Preferences prefs;
char nodeName[rfc::MAX_NODE_NAME + 1] = {};
bool prefsReady = false, registered = false, confirmQueued = false;
uint8_t deviceUid[6];
char deviceText[13];
uint32_t joinAt = 0, joinId = 1;
RFCButton prg;
bool hasStoredId=false, pairing=false;
uint32_t pairingUntil=0;

uint8_t activeTxDbm = RF_POWER_DBM;
SX1262 radio = new Module(8, 14, 12, 13, SPI);
// NSS, DIO1, reset, busy
Adafruit_SSD1306 oled(128, 64, &Wire, 21);
bool oledReady = false, radioReady = false;
volatile bool receivedFlag = false;
uint32_t sessionId = 1, lastHeartbeat = 0;
uint32_t nextTxAt = 0;
bool txCooling = false;
rfc::Seen seen;
char inputLine[192];
size_t inputLength = 0;
bool inputInvalid = false;
uint32_t displayedCount = 0;
