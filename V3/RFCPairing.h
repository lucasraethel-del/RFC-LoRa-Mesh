// RFCPairing.h
// Verarbeitet den PRG-Taster und das zeitlich begrenzte Kopplungsfenster.

#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"
#include "RFCInbox.h"

// Prüft den entprellten PRG-Taster und beendet abgelaufene Kopplungsfenster.
inline void pollButton() {
  const uint32_t now=millis();
  if(prg.update(digitalRead(PRG_PIN)==LOW,now)) {
    if(!radioReady || !prefsReady) {
      event("pairing_unavailable");
      return;
    }
    pairing=true;
    pairingUntil=now+PAIRING_MS;
    if(++joinId==0) ++joinId;
    confirmQueued=false;
    joinAt=now+200+(esp_random()%1800);
    displayText("V3 Kopplung...","V4 muss im Suchmodus sein. Warte auf ID.","Max. 120 Sekunden");
    event("pairing_started");
  }
  if (prg.takeShortPress()) confirmDisplayedMessage();
  if(pairing && rfc::due(now,pairingUntil)) {
    pairing=false;
    if(++joinId==0) ++joinId;
    // Reject late replies for the closed attempt.
    displayText("Kopplung abgelaufen",registered ? "Bestehende ID bleibt erhalten." : "Erst V4, dann V3: PRG jeweils 3s halten.","PRG: neuer Versuch");
    event("pairing_timeout");
    inbox::show();
  }
}
