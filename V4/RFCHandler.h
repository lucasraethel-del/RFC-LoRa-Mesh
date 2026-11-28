// RFCHandler.h
// Zentrale Verarbeitung validierter Funkpakete. Die Protokollprüfung erfolgt vorher.
// Technischer Empfang und menschliche Lesebestätigung sind unterschiedliche Ereignisse.

#pragma once
#include "RFCServices.h"
#include "RFCMqttSn.h"
#include "RFCRadioPing.h"
#include "RFCTxPower.h"
#include "RFCNeighbors.h"
#include "RFCDisplay.h"
#include "RFCReadReceipts.h"
#include "RFCRegistration.h"

// Ordnet ein ACK der wartenden Unicast-Nachricht zu und verlangt den letzten Rückweg-Schritt.
inline bool ackMatches(const rfc::Packet& p) {
  return waitingAck && p.type == rfc::ACK && p.cursor == 0 && p.source == pending.destination &&
  p.destination == LOCAL_ID && p.session == pending.session && p.id == pending.id;
}

// Ein vom Pi gespeicherter Lesebeleg belegt auch die Zustellung.
inline void completeFromRead(const rfc::Packet& p) {
  if (!waitingAck) return;
  if (broadcastJob.active) {
    confirmBroadcastRecipient(p, "null", "null");
    return;
  }
  if (p.source != pending.destination || p.destination != LOCAL_ID ||
      p.session != pending.session || p.id != pending.id) return;
  waitingAck = false;
  char message[rfc::MAX_TEXT + 1] = {};
  memcpy(message, pending.payload, pending.length);
  displayText("V3 hat gelesen", message, "Pi bestaetigt");
  status("status");
}

inline void handlePacket(const rfc::Packet& p, float rssi, float snr) {
  if (p.type == rfc::MQTT_SN) { snTransport::receive(p, rssi, snr); return; }
  if (p.type == rfc::POWER_RESULT) { txPower::receive(p); return; }
  if (p.type == rfc::RADIO_PONG) { radioPing::receive(p, rssi, snr); return; }
  if (neighbors::receive(p, rssi, snr)) return;
  if (receipts::receive(p, rssi, snr)) return;
  if(p.type==rfc::JOIN || p.type==rfc::CONFIRM) {
    if (p.type == rfc::JOIN && !rememberRegistrationRoute(p)) return;
    if (p.type == rfc::CONFIRM && p.cursor != p.routeLength) return;
    char uid[13];
    rfc::uidText(p.payload,uid);
    Serial.printf("{\"type\":\"%s\",\"uid\":\"%s\",\"boot\":%lu,\"request\":%lu,\"node\":%u,\"rssi\":%.1f,\"snr\":%.1f,\"pair_token\":%lu,\"button\":%s,\"node_name\":%s}\n",
    p.type==rfc::JOIN ? "join_request" : "join_confirm",uid,(unsigned long)p.session,(unsigned long)p.id,p.source,rssi,snr,(unsigned long)(pairingOpen() ? pairingEpoch : 0),
    (p.type==rfc::JOIN && p.payload[6]==1) ? "true" : "false",
    (p.type==rfc::JOIN && (p.attempt & rfc::JOIN_SUPPORTS_NAME)) ? "true" : "false");
    if(p.type==rfc::CONFIRM && pairingOpen()) lastPaired=p.source;
    return;
  }
  if (broadcastJob.active) {
    handleBroadcastAck(p,rssi,snr);
    return;
  }
  if (!ackMatches(p)) return;
  waitingAck = false;
  char message[rfc::MAX_TEXT + 1];
  memcpy(message, pending.payload, pending.length);
  message[pending.length] = 0;
  displayText("V3 hat empfangen", message, p.payload[0] ? "OLED initialisiert" : "V3 OLED fehlt!");
  Serial.printf("{\"type\":\"delivered\",\"id\":%lu,\"session\":%lu,\"from\":%u,\"to\":%u,\"oled\":%s,\"rssi\":%.1f,\"snr\":%.1f,\"rtt_ms\":%lu,\"hops\":%u,\"route\":[",
  (unsigned long)p.id, (unsigned long)p.session, p.source, p.destination,
  p.payload[0] ? "true" : "false", rssi, snr, (unsigned long)(millis() - sentAt), p.routeLength-1);
  for(uint8_t i=0;i<p.routeLength;++i) Serial.printf("%s%u",i ? "," : "",p.route[i]);
  Serial.println("]}");
}
