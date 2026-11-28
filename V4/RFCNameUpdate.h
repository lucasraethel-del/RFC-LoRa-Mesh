#pragma once
#include "RFCServices.h"

namespace names {
  struct Update {
    rfc::Packet packet;
    uint32_t expires = 0;
  };
  static Update pendingNames[8];
  static uint32_t nextId = 0;

  // NAME:<Node-ID>:<Name>. Ein leerer Name stellt die Standardanzeige wieder her.
  inline void queue(const char* text) {
    uint32_t destination = 0;
    const uint32_t now = millis();
    if (!rfc::number(text, destination, ':') || destination < 3 || destination > 254 ||
        strlen(text) > rfc::MAX_NODE_NAME) {
      event("invalid_name_update");
      return;
    }

    rfc::Packet packet;
    packet.type = rfc::NAME_UPDATE;
    packet.source = BRIDGE_ID;
    packet.destination = destination;
    packet.session = sessionId;
    if (++nextId == 0) ++nextId;
    packet.id = nextId;
    packet.length = strlen(text);
    memcpy(packet.payload, text, packet.length);
    rfc::startRoute(packet);
    if (!rfc::valid(packet)) {
      event("invalid_name_update");
      return;
    }

    Update* slot = nullptr;
    for (auto& update : pendingNames) {
      if (update.packet.destination == destination) {
        slot = &update;
        break;
      }
      if (!slot && (!update.packet.id || rfc::due(now, update.expires))) slot = &update;
    }
    if (!slot) {
      event("name_update_queue_full", packet.id);
      return;
    }
    slot->packet = packet;
    slot->expires = now + rfc::NAME_UPDATE_MS;
  }

  inline void poll() {
    if (!radioReady || cooldown()) return;
    for (auto& update : pendingNames) {
      if (!update.packet.id) continue;
      if (rfc::due(millis(), update.expires)) {
        event("name_update_expired", update.packet.id);
        update.packet.id = 0;
        continue;
      }
      const int result = transmitPacket(update.packet);
      event(result == RADIOLIB_ERR_NONE ? "name_update_sent" : "name_update_tx_error",
            update.packet.id, result);
      if (result == RADIOLIB_ERR_NONE) update.packet.id = 0;
      return;
    }
  }
}
