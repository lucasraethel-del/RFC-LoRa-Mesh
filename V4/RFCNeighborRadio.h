#pragma once
#include "RFCServices.h"
#include <math.h>

namespace neighbors {
  inline bool validSignal(float rssi, float snr) {
    return rssi >= -200 && rssi <= 0 && snr >= -32 && snr <= 31.75f;
  }

  inline uint32_t& nextBeaconAt() {
    static uint32_t next = millis() + 5000 + esp_random() % 25000;
    return next;
  }

  inline bool beaconDue() {
    const uint32_t next = nextBeaconAt();
    return rfc::due(millis(), next) && !cooldown();
  }

  inline void sendBeacon(uint8_t distance, uint8_t nextHop, uint16_t age) {
    static uint32_t sequence = 0;
    rfc::Packet beacon;
    beacon.type = rfc::NEIGHBOR_BEACON;
    beacon.source = LOCAL_ID;
    beacon.destination = 255;
    beacon.session = sessionId;
    if (++sequence == 0) ++sequence;
    beacon.id = sequence;
    beacon.length = rfc::GATEWAY_ADVERT_SIZE;
    beacon.payload[0] = distance;
    beacon.payload[1] = nextHop;
    beacon.payload[2] = age & 0xff;
    beacon.payload[3] = age >> 8;
    transmitPacket(beacon);
    nextBeaconAt() = millis() + 45000 + esp_random() % 30000;
  }
}
