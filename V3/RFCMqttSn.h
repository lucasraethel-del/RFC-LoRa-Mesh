#pragma once
#include "RFCInbox.h"

// MQTT-SN 1.2, clean session, normal topic, requested QoS 1.
namespace snClient {
  enum Phase { Connecting, Subscribing, Online };
  static Phase phase = Connecting;
  static uint8_t owner;
  static uint16_t subscription;
  static uint32_t sequence, request, next;
  static bool awaitingPing;
  static uint8_t attempt;

  inline void poll() {
    if (!registered || owner != NODE_ID) {
      owner = NODE_ID;
      request = 0;
      phase = Connecting;
      awaitingPing = false;
      next = millis();
    }
    if (!registered || confirmQueued || !radioReady || !rfc::due(millis(), next) || mesh::busy()) return;
    if (awaitingPing) { phase = Connecting; awaitingPing = false; request = 0; }
    rfc::Packet p;
    p.type = rfc::MQTT_SN;
    p.source = NODE_ID;
    p.destination = BRIDGE_ID;
    p.session = sessionId;
    if (!request || attempt == 255) {
      if (!++sequence) ++sequence;
      request = sequence;
      attempt = 0;
    }
    p.id = request;
    p.attempt = attempt;
    rfc::startRoute(p);
    auto b = p.payload;
    if (phase == Connecting) {
      b[1] = 4; b[2] = 4; b[3] = 1; // CONNECT, CleanSession, protocol ID
      b[4] = 3; b[5] = 132; // keepalive 900 seconds
      p.length = 6 + snprintf((char*)b + 6, sizeof(p.payload)-6, "rfc-%u", NODE_ID);
    } else if (phase == Subscribing) {
      b[1] = 0x12; b[2] = attempt ? 0xa0 : 0x20;
      subscription = uint16_t(sequence) ? uint16_t(sequence) : 1;
      b[3] = subscription >> 8; b[4] = subscription;
      p.length = 5 + snprintf((char*)b + 5, sizeof(p.payload)-5, "rfc/nodes/%u/inbox", NODE_ID);
    } else {
      p.length = 2; b[1] = 0x16; // PINGREQ
    }
    b[0] = p.length;
    if (mesh::enqueue(p)) {
      ++attempt;
      awaitingPing = phase == Online;
      next = millis() + 90000 + esp_random() % 15000;
    }
  }

  inline void receive(const rfc::Packet& p) {
    if (p.source != BRIDGE_ID || p.destination != NODE_ID) return;
    const auto b = p.payload;
    if (b[1] != 0x0c) {
      if (p.session != sessionId || p.id != request) return;
      if (b[1] == 5 && p.length == 3 && !b[2] && phase == Connecting) {
        request = 0;
        phase = Subscribing;
        next = millis();
      } else if (b[1] == 0x13 && p.length == 8 && b[2] == 0x20 &&
                 !b[3] && b[4] == NODE_ID && b[5] == (subscription >> 8) &&
                 b[6] == uint8_t(subscription) && !b[7] && phase == Subscribing) {
        request = 0;
        phase = Online;
        next = millis() + 420000;
        event("mqttsn_subscribed", NODE_ID);
      } else if (b[1] == 0x17 && p.length == 2 && phase == Online && awaitingPing) {
        request = 0;
        awaitingPing = false;
        next = millis() + 420000;
      } else if (b[1] == 0x18 && p.length == 2) {
        phase = Connecting;
        request = 0;
        awaitingPing = false;
        next = millis();
      }
      return;
    }
    if (phase != Online || p.length < 8 || (b[2] & 0x7f) != 0x20 ||
        b[3] || b[4] != NODE_ID || !(b[5] || b[6])) return;
    rfc::Packet message = p;
    message.type = rfc::DATA;
    message.length -= 7;
    memcpy(message.payload, b + 7, message.length);
    if (!rfc::valid(message)) return;
    if (!seen.contains(p.source, p.session, p.id)) {
      if (!inbox::accept(message)) return;
      seen.add(p.source, p.session, p.id);
      ++displayedCount;
    }
    rfc::Packet ack;
    ack.type = rfc::MQTT_SN;
    ack.source = NODE_ID;
    ack.destination = BRIDGE_ID;
    ack.session = p.session;
    ack.id = p.id;
    ack.attempt = p.attempt;
    rfc::startRoute(ack);
    ack.length = ack.payload[0] = 7;
    ack.payload[1] = 0x0d;
    memcpy(ack.payload + 2, b + 3, 4);
    if (!mesh::known(p) && mesh::enqueue(ack)) mesh::remember(p);
  }
}
