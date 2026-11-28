#pragma once
#include "RFCNeighborRadio.h"

namespace neighbors {
  inline void pollBeacon() {
    if (radioReady && !pairingOpen() && !messageQueued && !waitingAck &&
        !broadcastJob.active && beaconDue()) {
      sendBeacon(0, 0, 0);
    }
  }

  inline void emit(uint8_t sender, uint8_t receiver, float rssi, float snr, uint8_t age) {
    Serial.printf("{\"type\":\"neighbor_signal\",\"from\":%u,\"to\":%u,\"rssi\":%.2f,\"snr\":%.2f,\"age_s\":%u}\n",
                  sender, receiver, rssi, snr, age);
  }

  inline bool receive(const rfc::Packet& p, float rssi, float snr) {
    if (p.type == rfc::NEIGHBOR_BEACON) {
      if (rfc::fieldNode(p.source) && validSignal(rssi, snr))
        emit(p.source, BRIDGE_ID, rssi, snr, 0);
      return true;
    }
    if (p.type != rfc::NEIGHBOR_REPORT) return false;

    // One report can reach the bridge by several paths. IDs rise per boot.
    struct ReportId { uint32_t session, id; };
    static ReportId latest[255] = {};
    ReportId& previous = latest[p.source];
    if (previous.session == p.session && previous.id >= p.id) return true;
    previous = {p.session, p.id};

    // The report's source measured every sample. RX metadata here describes
    // the report transport and is unrelated to the reported signal.
    for (uint8_t i = 0; i < p.length; i += rfc::NEIGHBOR_SAMPLE_SIZE)
      emit(p.payload[i], p.source, int(p.payload[i + 1]) - 200,
           (int(p.payload[i + 2]) - 128) / 4.0f, p.payload[i + 3]);
    return true;
  }
}

inline void pollNeighborBeacon() {
  neighbors::pollBeacon();
}
