// RFC firmware: initialization and main execution order remain visible here.
// Header implementations are included only from this .ino translation unit.
#include "RFCState.h"
#include "RFCServices.h"
#include "RFCDisplay.h"
#include "RFCLog.h"
#include "RFCRadio.h"
#include "RFCPairing.h"
#include "RFCRegistration.h"
#include "RFCHandler.h"
#include "RFCSerial.h"
#include "RFCHardware.h"
#include "RFCMaintenance.h"

// Arduino ruft setup() genau einmal nach Einschalten oder Reset auf.
void setup() {
  beginHardware();
}

// Arduino wiederholt loop() dauerhaft. Jede poll-Funktion prüft kurz ihre Aufgabe
// und kehrt zurück. Nur transmitPacket() wartet während der eigentlichen Funksendung.
void loop() {
  pollButton();
  // Eingaben zuerst erfassen, damit die Bedienung reaktionsfähig bleibt.
  pollRadio();
  // Empfangene Funkpakete prüfen und zustellen/weiterleiten.
  pollSerial();
  // Kommandos vom Pi bzw. USB-Terminal verarbeiten.
  pollInbox();
  // LED aktualisieren und neue Lesebelege zur Sendung vorbereiten.
  mesh::poll();
  // Ein fälliges Paket aus der Mesh-Warteschlange senden.
  pollRegistration();
  snClient::poll();
  pollMaintenance();
  neighbors::poll();
  if (oledReady) rfcpower::poll(oled);
  delay(1);
}
