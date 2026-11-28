// RFCMaintenance.h
// Regelmäßige Wartungsaufgaben wie Heartbeat und abgelaufene Zustellfristen.
// Die Funktion wird häufig aus loop() aufgerufen und wartet nicht aktiv auf Fristen.

#pragma once
#include "RFCServices.h"
#include "RFCRadioPing.h"
#include "RFCDisplay.h"

// Prüft Heartbeat und gegebenenfalls abgelaufene ACK-Wartezeiten.
inline void pollMaintenance() {
  radioPing::poll();
  txPower::poll();
  pollBroadcast();
  if (!broadcastJob.active && waitingAck && millis() - sentAt >= rfc::MESH_TIMEOUT_MS) {
    waitingAck = false;
    event("timeout", pending.id);
    displayText("Keine Bestaetigung", "V3 und Antennen pruefen. Nachricht kann trotzdem angekommen sein.", "Kein Auto-Retry");
  }
  if (millis() - lastHeartbeat >= 5000) {
    lastHeartbeat = millis();
    if (Serial) status("heartbeat");
  }
}
