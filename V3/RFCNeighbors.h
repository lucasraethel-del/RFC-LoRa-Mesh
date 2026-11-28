#pragma once
#include "RFCNeighborRadio.h"
#include "RFCMesh.h"

namespace neighbors {
  struct Sample {
    uint32_t measuredAt = 0;
    uint8_t rssi = 0, snr = 0;
    bool pending = false;
  };
  static Sample samples[255];
  static uint8_t localId = 0;

  inline void checkLocalId() {
    if (localId == NODE_ID) return;
    for (auto& sample : samples) sample.pending = false;
    localId = NODE_ID;
    mesh::gateway.useNode(NODE_ID);
  }

  inline bool receive(const rfc::Packet& p, float rssi, float snr) {
    if (p.type != rfc::NEIGHBOR_BEACON) return false;
    checkLocalId();
    if (p.source == NODE_ID || !validSignal(rssi, snr)) return true;
    mesh::gateway.heard(p, millis());
    Sample& sample = samples[p.source];
    sample.measuredAt = millis();
    sample.rssi = lroundf(rssi) + 200;
    sample.snr = lroundf(snr * 4) + 128;
    sample.pending = true;
    return true;
  }

  inline void poll() {
    if (!registered || !radioReady) return;
    checkLocalId();
    if (mesh::busy() || cooldown()) return;
    // Stagger reports independently of beacons and rotate through senders.
    static uint32_t nextReport = millis() + 15000 + esp_random() % 30000;
    static uint32_t sequence = 0;
    static uint8_t nextSender = 1;
    const uint32_t now = millis();
    if (rfc::due(now, nextReport)) {
      rfc::Packet report;
      report.type = rfc::NEIGHBOR_REPORT;
      report.source = NODE_ID;
      report.destination = BRIDGE_ID;
      report.session = sessionId;
      if (++sequence == 0) ++sequence;
      report.id = sequence;
      rfc::startRoute(report);
      uint8_t sender = nextSender;
      do {
        Sample& sample = samples[sender];
        const uint32_t age = (now - sample.measuredAt) / 1000;
        if (age >= rfc::NEIGHBOR_MAX_AGE_S) sample.pending = false;
        if (sample.pending) {
          report.payload[report.length++] = sender;
          report.payload[report.length++] = sample.rssi;
          report.payload[report.length++] = sample.snr;
          report.payload[report.length++] = age;
        }
        sender = sender == 254 ? 1 : sender + 1;
      } while (sender != nextSender && report.length < rfc::NEIGHBOR_BATCH * rfc::NEIGHBOR_SAMPLE_SIZE);
      nextReport = now + 35000 + esp_random() % 20000;
      if (report.length) {
        if (transmitPacket(report) == RADIOLIB_ERR_NONE) {
          for (uint8_t i = 0; i < report.length; i += rfc::NEIGHBOR_SAMPLE_SIZE)
            samples[report.payload[i]].pending = false;
          nextSender = sender;
        }
        return;
      }
    }
    if (beaconDue()) {
      const auto route = mesh::gateway.best(millis());
      sendBeacon(route.distance, route.nextHop, route.age);
    }
  }
}
