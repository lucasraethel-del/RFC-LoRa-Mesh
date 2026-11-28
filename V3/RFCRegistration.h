// RFCRegistration.h
// Verarbeitet Geräte-UID, zentrale ID-Zuweisung und deren Bestätigung.
// Zuständig für Registrierung, nicht für das Weiterleiten von Nutzdaten.

#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"
#include "RFCMesh.h"
#include "RFCInbox.h"

static uint8_t joinAttempt = rfc::JOIN_SUPPORTS_NAME;
static rfc::Packet registrationConfirm;

// Sendet fällige Registrierungsanfragen oder Bestätigungen über Funk.
inline void pollRegistration() {
  if (!radioReady || mesh::busy() || cooldown()) return;
  if (confirmQueued) {
    confirmQueued = transmitPacket(registrationConfirm) != RADIOLIB_ERR_NONE;
    return;
  }
  if (!pairing && !hasStoredId) return;
  if (!rfc::due(millis(),joinAt)) return;
  rfc::Packet p;
  p.type=rfc::JOIN;
  p.attempt = joinAttempt;
  joinAttempt += 2;
  p.source=0;
  p.destination=BRIDGE_ID;
  p.session=sessionId;
  p.id=joinId;
  p.length=7;
  memcpy(p.payload,deviceUid,6);
  p.payload[6]=pairing ? 1 : 0;
  transmitPacket(p);
  joinAt=millis()+(registered && !pairing ? 300000 : 20000)+(esp_random()%10000);
}

inline bool saveNodeName(const uint8_t* payload, size_t length, bool& changed) {
  char name[rfc::MAX_NODE_NAME + 1] = {};
  memcpy(name, payload, length);
  if (strcmp(nodeName, name) == 0) return true;
  if (!prefsReady || prefs.putBytes("name", name, sizeof(name)) != sizeof(name)) {
    event("name_storage_error");
    return false;
  }
  memcpy(nodeName, name, sizeof(nodeName));
  changed = true;
  return true;
}

inline void handleNameUpdate(const rfc::Packet& packet) {
  static uint32_t lastSession = 0, lastId = 0;
  if (packet.destination != NODE_ID ||
      (packet.session == lastSession && int32_t(packet.id - lastId) <= 0)) return;

  bool changed = false;
  if (!saveNodeName(packet.payload, packet.length, changed)) return;
  lastSession = packet.session;
  lastId = packet.id;
  if (changed && !pairing) {
    if (inbox::shown >= 0) inbox::show();
    else displayText("RFC V3", "Bereit fuer Nachrichten", "");
  }
  event("name_updated", packet.id);
}

// Akzeptiert nur eine Zuweisung für diese Geräte-UID und diesen Registrierungsversuch.
inline bool handleAssignment(const rfc::Packet& p) {
  if (p.type!=rfc::ASSIGN) return false;
  if (!pairing && !hasStoredId) return true;
  if (p.session!=sessionId || p.id!=joinId || memcmp(p.payload,deviceUid,6)) return true;
  const uint8_t assigned=p.payload[6];
  if(!prefsReady || (prefs.getUChar("node",0)!=assigned && prefs.putUChar("node",assigned)!=1)) {
    event("id_storage_error");
    return true;
  }
  bool changed=pairing || !registered || NODE_ID!=assigned;
  const bool nameSynced = p.length > 7 && saveNodeName(p.payload + 7, p.length - 7, changed);
  NODE_ID=assigned;
  registered=true;
  registrationConfirm.type = rfc::CONFIRM;
  registrationConfirm.source = assigned;
  registrationConfirm.destination = BRIDGE_ID;
  registrationConfirm.session = p.session;
  registrationConfirm.id = p.id;
  registrationConfirm.routeLength = p.routeLength;
  memcpy(registrationConfirm.route, p.route, p.routeLength);
  registrationConfirm.length = 6;
  memcpy(registrationConfirm.payload, deviceUid, 6);
  confirmQueued=true;
  hasStoredId=true;
  pairing=false;
  joinAt=millis()+300000+(esp_random()%10000);
  Serial.printf("{\"type\":\"registered\",\"uid\":\"%s\",\"node\":%u,\"name_synced\":%s}\n",
                deviceText, NODE_ID, nameSynced ? "true" : "false");
  if(changed) {
    displayText("RFC V3", "Registration OK.\n\nBereit fuer\nNachrichten", "");
    inbox::show();
  }
  return true;
}
