#pragma once
#include "RFCServices.h"

namespace snTransport {
  static rfc::Packet queue[12];
  static uint8_t head, count;
  inline void receive(const rfc::Packet& p, float rssi, float snr) {
    if (p.destination != LOCAL_ID) return;
    Serial.printf("{\"type\":\"mqttsn\",\"from\":%u,\"session\":%lu,\"id\":%lu,\"attempt\":%u,\"rssi\":%.1f,\"snr\":%.1f,\"hex\":\"",
      p.source, (unsigned long)p.session, (unsigned long)p.id, p.attempt, rssi, snr);
    for (unsigned i = 0; i < p.length; ++i) Serial.printf("%02x", p.payload[i]);
    Serial.println("\"}");
  }
  inline int digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
  }
  inline void push(const char* s) {
    rfc::Packet p;
    uint32_t dest, attempt, bridge;
    if (!rfc::number(s, bridge, ':') || bridge != sessionId ||
        !rfc::number(s, dest, ':') || dest < 3 || dest > 254 ||
        !rfc::number(s, p.session, ':') || !rfc::number(s, p.id, ':') ||
        !rfc::number(s, attempt, ':') || attempt > 255) { event("invalid_sn_command"); return; }
    p.type = rfc::MQTT_SN; p.source = LOCAL_ID; p.destination = dest; p.attempt = attempt;
    rfc::startRoute(p);
    while (*s) {
      int hi = digit(*s++), lo = digit(*s++);
      if (hi < 0 || lo < 0 || p.length == rfc::MAX_SN_FRAME) { event("invalid_sn_command"); return; }
      p.payload[p.length++] = (hi << 4) | lo;
    }
    if (!rfc::valid(p)) { event("invalid_sn_command"); return; }
    if (count == 12) { event("mqttsn_queue_full", p.id); return; }
    queue[(head + count) % 12] = p;
    ++count;
  }
  inline void poll() {
    if (!count || !radioReady || cooldown()) return;
    const auto& p = queue[head];
    const int result = transmitPacket(p);
    if (result != RADIOLIB_ERR_NONE) event("mqttsn_tx_error", p.id, result);
    else if (p.payload[1] == 0x0c) event("sent", p.id);
    head = (head + 1) % 12;
    --count;
  }
}
