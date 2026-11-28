// RFCLog.h
// Gibt Diagnoseereignisse und Status als JSON-Zeilen über USB/Serial aus.
// Der Pi verarbeitet diese Zeilen nach einem JSON-Node in Node-RED.

#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"
#include "RFCReadReceipts.h"

// Meldet ein einzelnes Diagnoseereignis; ändert weder Paketstatus noch Datenbank selbst.
inline void event(const char* type, uint32_t id, int code) {
  Serial.printf("{\"type\":\"%s\",\"id\":%lu,\"session\":%lu,\"node\":%u,\"code\":%d}\n",
  type, (unsigned long)id, (unsigned long)sessionId, LOCAL_ID, code);
}

// Meldet Bereitschaft, Sitzung, Sendepause und noch ausstehende Arbeit als JSON.
inline void status(const char* type) {
  Serial.printf("{\"type\":\"%s\",\"node\":%u,\"session\":%lu,\"radio\":%s,\"oled\":%s,\"pending\":%s,\"wait_ms\":%lu,\"count\":%lu}\n",
  type, LOCAL_ID, (unsigned long)sessionId, radioReady ? "true" : "false",
  oledReady ? "true" : "false", (messageQueued || waitingAck || receipts::busy()) ? "true" : "false",
  (unsigned long)cooldown(), (unsigned long)displayedCount);
}
