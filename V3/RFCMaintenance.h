// RFCMaintenance.h
// Regelmäßige Wartungsaufgaben wie Heartbeat und abgelaufene Zustellfristen.
// Die Funktion wird häufig aus loop() aufgerufen und wartet nicht aktiv auf Fristen.

#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"

// Prüft Heartbeat und gegebenenfalls abgelaufene ACK-Wartezeiten.
inline void pollMaintenance() {
  if (millis() - lastHeartbeat >= 5000) {
    lastHeartbeat = millis();
    if (Serial) status("heartbeat");
  }
}
