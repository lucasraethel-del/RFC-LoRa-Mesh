#pragma once
#include "RFCServices.h"

// Diagnosepakete verwenden eine eigene ID und bleiben unabhängig von Nachrichten-ACKs.
namespace radioPing {
  static rfc::Packet pendingPing;
  static uint32_t startedAt = 0;
  static bool waiting = false;

  inline void report(const char* state, uint32_t id, uint32_t target) {
    Serial.printf("{\"type\":\"radio_ping\",\"state\":\"%s\",\"id\":%lu,\"target\":%lu}\n",
                  state, (unsigned long)id, (unsigned long)target);
  }

  inline void start(const char* args) {
    uint32_t target, id;
    if (!rfc::number(args, target, ':') || !rfc::number(args, id, 0) ||
        !id || target < 3 || target > 254) {
      event("invalid_command");
      return;
    }
    if (!radioReady) { report("radio_unavailable", id, target); return; }
    if (waiting || messageQueued || waitingAck || broadcastJob.active) {
      report("busy", id, target);
      return;
    }
    if (cooldown()) { report("cooldown", id, target); return; }
    rfc::Packet ping;
    ping.type = rfc::RADIO_PING;
    ping.source = LOCAL_ID;
    ping.destination = (uint8_t)target;
    ping.id = id;
    ping.session = sessionId;
    rfc::startRoute(ping);
    if (transmitPacket(ping) != RADIOLIB_ERR_NONE || !radioReady) {
      report("tx_error", id, target);
      return;
    }
    startedAt = millis();
    pendingPing = ping;
    waiting = true;
    report("sent", id, target);
  }

  inline void receive(const rfc::Packet& p, float rssi, float snr) {
    if (!waiting || p.cursor || p.destination != LOCAL_ID || p.source != pendingPing.destination ||
        p.session != pendingPing.session || p.id != pendingPing.id) return;
    waiting = false;
    Serial.printf("{\"type\":\"radio_ping\",\"state\":\"pong\",\"id\":%lu,\"target\":%u,"
                  "\"rtt_ms\":%lu,\"rssi\":%.1f,\"snr\":%.1f,\"hops\":%u}\n",
                  (unsigned long)p.id, p.source, (unsigned long)(millis() - startedAt),
                  rssi, snr, p.routeLength - 1);
  }

  inline void poll() {
    if (waiting && millis() - startedAt >= rfc::MESH_TIMEOUT_MS) {
      waiting = false;
      report("timeout", pendingPing.id, pendingPing.destination);
    }
  }
}
