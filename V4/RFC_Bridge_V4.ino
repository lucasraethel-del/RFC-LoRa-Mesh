// RFC firmware: initialization and main execution order remain visible here.
// Header implementations are included only from this .ino translation unit.
#include "RFCState.h"
#include "RFCServices.h"
#include "RFCDisplay.h"
#include "RFCLog.h"
#include "RFCRadio.h"
#include "RFCPairing.h"
#include "RFCRegistration.h"
#include "RFCBroadcast.h"
#include "RFCHandler.h"
#include "RFCSerial.h"
#include "RFCHardware.h"
#include "RFCMaintenance.h"
#include "RFCGNSS.h"
#include "RFCPiStatus.h"

void setup() {
  beginHardware();
  beginGnss();
  initLED();
  showSplash();
}

void loop() {
  // Raspberry-Pi-Verbindung ueberwachen.
  pollPiConnection();


  pollLED();                  // LED-Signale verarbeiten.
  pollButton();               // Eingaben zuerst erfassen, damit die Bedienung reaktionsfähig bleibt.
  pollRadio();                // Empfangene Funkpakete prüfen und zustellen/weiterleiten.
  pollSerial();               // Kommandos vom Pi bzw. USB-Terminal verarbeiten.
  pollReceipt();              // Vom Pi gespeicherte Lesebelege über Funk bestätigen.
  pollAssignments();
  names::poll();
  pollMessage();
  snTransport::poll();
  pollMaintenance();
  pollNeighborBeacon();
  pollGnss(BRIDGE_ID);        //GPS Daten
  pollPiStatus();

  delay(1);
}
