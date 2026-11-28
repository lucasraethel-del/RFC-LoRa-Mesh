// RFCHandler.h
// Zentrale Verarbeitung validierter Funkpakete. Die Protokollprüfung erfolgt vorher.
// Technischer Empfang und menschliche Lesebestätigung sind unterschiedliche Ereignisse.

#pragma once
#include "RFCServices.h"
#include "RFCNeighbors.h"
#include "RFCDisplay.h"
#include "RFCMesh.h"
#include "RFCMqttSn.h"

// Zentrale Paketverarbeitung der V3.
// Fremde Nachrichten werden weitergeleitet; eigene landen im Posteingang.
inline void handlePacket(const rfc::Packet& packet, float rssi, float snr) {
  if (packet.type == rfc::JOIN || packet.type == rfc::CONFIRM ||
      (packet.type == rfc::ASSIGN && packet.cursor)) {
    mesh::forwardRegistration(packet);
    return;
  }
  if (handleAssignment(packet)) return;
  if (!registered) {
    if (packet.type == rfc::POWER_SET) event("tx_power_unregistered", packet.id);
    return;
  }
  if (neighbors::receive(packet, rssi, snr)) return;
  if (mesh::forward(packet)) return;
  if (packet.type == rfc::MQTT_SN) { snClient::receive(packet); return; }
  if ((packet.type == rfc::RADIO_PING || packet.type == rfc::POWER_SET) && packet.destination == NODE_ID) {
    if (mesh::known(packet)) return;
    rfc::Packet pong = packet;
    pong.type = rfc::RADIO_PONG;
    if (packet.type == rfc::POWER_SET) {
      static uint32_t lastSession = 0, lastId = 0;
      if (packet.session == lastSession && int32_t(packet.id - lastId) < 0) return;
      lastSession = packet.session;
      lastId = packet.id;
      pong.type = rfc::POWER_RESULT;
      const bool applied = setTransmitPower(packet.payload[0]);
      if (!applied) pong.payload[0] = rfc::POWER_FAILED;
      event(applied ? "tx_power_applied" : "tx_power_failed", packet.id, packet.payload[0]);
    }
    pong.source = NODE_ID;
    pong.destination = BRIDGE_ID;
    pong.route[pong.routeLength++] = NODE_ID;
    pong.cursor = pong.routeLength - 2;
    if (mesh::enqueue(pong)) mesh::remember(packet);
    return;
  }
  if (packet.type == rfc::NAME_UPDATE) {
    handleNameUpdate(packet);
    return;
  }
  if (handleReadOk(packet)) return;

  const bool broadcast = packet.type == rfc::BROADCAST && packet.destination == 255;
  const bool unicast = packet.type == rfc::DATA && packet.destination == NODE_ID;
  if (packet.source != BRIDGE_ID || (!broadcast && !unicast)) return;

  inbox::syncClock(packet.txUtc);

  const bool duplicate = seen.contains(packet.source, packet.session, packet.id);
  if (!duplicate) {
    // Erst speichern, dann als gesehen markieren und technisch bestätigen.
    if (!inbox::accept(packet)) return;
    seen.add(packet.source, packet.session, packet.id);
    ++displayedCount;
  }
  Serial.printf("{\"type\":\"received\",\"id\":%lu,\"session\":%lu,\"duplicate\":%s,\"oled\":%s,\"rssi\":%.1f,\"snr\":%.1f}\n",
  (unsigned long)packet.id, (unsigned long)packet.session, duplicate ? "true" : "false",
  oledReady ? "true" : "false", rssi, snr);
  if (mesh::known(packet)) return;

  // Dieses ACK bestätigt lediglich den Empfang. PRG erzeugt später separat READ.
  rfc::Packet ack;
  ack.type = rfc::ACK;
  ack.source = NODE_ID;
  ack.destination = packet.source;
  ack.session = packet.session;
  ack.id = packet.id;
  ack.attempt = packet.attempt;
  ack.length = 1;
  ack.payload[0] = oledReady ? 1 : 0;
  if (broadcast) {
    ack.routeLength = 1;
    ack.route[0] = packet.source;
  } else {
    ack.routeLength = packet.routeLength;
    memcpy(ack.route, packet.route, packet.routeLength);
  }
  ack.route[ack.routeLength++] = NODE_ID;
  ack.cursor = ack.routeLength - 2;
  const uint32_t jitter = broadcast ? esp_random() % (rfc::ACK_JITTER_MS + 1) : 0;
  if (mesh::enqueue(ack, jitter)) mesh::remember(packet);
}
