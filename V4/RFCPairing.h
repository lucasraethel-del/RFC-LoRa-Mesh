// RFCPairing.h
// Verarbeitet den PRG-Taster und das zeitlich begrenzte Kopplungsfenster.

#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"

// Vergleicht kurze Zeitfristen auch dann korrekt, wenn millis() seinen 32-Bit-Zähler überläuft.
// Prüft, ob das manuell geöffnete Kopplungsfenster noch gültig ist.
inline bool pairingOpen() {
  return pairing && !rfc::due(millis(),pairingUntil);
}

// Prüft den entprellten PRG-Taster und beendet abgelaufene Kopplungsfenster.
inline void pollButton() {
  const uint32_t now=millis();
  if(prg.update(digitalRead(PRG_PIN)==LOW,now)) {
    if(!radioReady) {
      event("pairing_unavailable");
      return;
    }
    pairing=!pairingOpen();
    if(pairing) {
      pairingUntil=now+PAIRING_MS;
      pairingEpoch=esp_random();
      if(!pairingEpoch) pairingEpoch=1;
      lastPaired=0;
      screenAt=now;
    }
    event(pairing ? "pairing_open" : "pairing_closed");
    if(!pairing) displayText("Suchmodus beendet","Bekannte Nodes bleiben verbunden.","PRG 3s: Suche");
  }
  if(pairing && !pairingOpen()) {
    pairing=false;
    event("pairing_closed");
    displayText("Suchmodus beendet","Zeitfenster abgelaufen. Bekannte IDs bleiben.","PRG 3s: neue Suche");
  }
  if(pairingOpen() && rfc::due(now,screenAt)) {
    screenAt=now+1000;
    char title[24],footer[24];
    snprintf(title,sizeof(title),"V4 Suche: %lus",(unsigned long)((pairingUntil-now+999)/1000));
    snprintf(footer,sizeof(footer),"Zuletzt gekoppelt: %u",lastPaired);
    displayText(title,"Am V3 PRG 3s halten. Mehrere V3 moeglich.",lastPaired ? footer : "Warte auf V3...");
  }
}
