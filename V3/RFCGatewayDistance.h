#pragma once
#include "RFCProtocol.h"

namespace rfc {
  struct GatewayRoute {
    uint8_t distance = GATEWAY_UNKNOWN;
    uint8_t nextHop = 0;
    uint16_t age = 0;
  };

  class GatewayDistances {
    struct Neighbor {
      GatewayRoute route;
      uint32_t heardAt = 0;
    };
    Neighbor neighbors[255];
    uint8_t ownId = 0;

  public:
    void useNode(uint8_t id) {
      if (id == ownId) return;
      for (auto& peer : neighbors) peer = Neighbor{};
      ownId = id;
    }

    // Only directly received beacons reach this function.
    void heard(const Packet& beacon, uint32_t now) {
      if (beacon.source == ownId || !radioNode(beacon.source)) return;
      Neighbor& peer = neighbors[beacon.source];
      peer.heardAt = now;
      peer.route = GatewayRoute{};
      if (beacon.source == 1) {
        peer.route.distance = 0;
      } else if (beacon.length == GATEWAY_ADVERT_SIZE) {
        peer.route.distance = beacon.payload[0];
        peer.route.nextHop = beacon.payload[1];
        peer.route.age = beacon.payload[2] | (uint16_t(beacon.payload[3]) << 8);
      }
    }

    GatewayRoute advertisedBy(uint8_t id, uint32_t now) {
      if (!radioNode(id)) return GatewayRoute{};
      Neighbor& peer = neighbors[id];
      const uint32_t elapsed = (now - peer.heardAt) / 1000;
      if (elapsed >= 165 || elapsed + peer.route.age + 1 >= GATEWAY_MAX_AGE_S)
        peer.route = GatewayRoute{};
      GatewayRoute route = peer.route;
      if (route.distance != GATEWAY_UNKNOWN)
        route.age += elapsed + 1;  // Age of gateway contact grows across every relay.
      return route;
    }

    GatewayRoute best(uint32_t now) {
      GatewayRoute route;
      for (uint16_t id = 1; id < 255; ++id) {
        const GatewayRoute peer = advertisedBy(id, now);
        if (peer.nextHop == ownId && peer.distance != 0) continue;
        if (peer.distance >= MAX_ROUTE - 1) continue;
        const uint8_t distance = peer.distance + 1;
        if (distance > route.distance || (distance == route.distance && peer.age >= route.age))
          continue;
        route.distance = distance;
        route.nextHop = id;
        route.age = peer.age;
      }
      return route;
    }

    uint32_t relayDelay(const GatewayRoute& sender, const GatewayRoute& local) const {
      if (sender.distance == GATEWAY_UNKNOWN || local.distance == GATEWAY_UNKNOWN) return 0;
      if (local.distance >= sender.distance) return 5000;
      return sender.nextHop == ownId ? 0 : 2500;
    }
  };
}
