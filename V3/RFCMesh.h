#pragma once
#include "RFCServices.h"
#include "RFCGatewayDistance.h"

// RFCMesh.h: Weiterleitung und Sendewarteschlange einer registrierten V3.
// DATA wird begrenzt verteilt. ACK/READ folgen dem Rückweg, READ_OK dem Hinweg.
// JOIN sammelt Zwischenknoten, ASSIGN und CONFIRM folgen dieser Route.
namespace mesh {
  constexpr uint8_t QUEUE_SIZE = 8;
  constexpr uint8_t CACHE_SIZE = 64;

  // Gleiche Nachricht + gleicher Pakettyp + gleicher Versuch = Duplikat.
  // Die Versuchsnummer lässt eine echte Wiederholung später erneut passieren.
  struct Key {
    uint32_t session = 0, id = 0, expires = 0;
    uint8_t type = 0, source = 0, destination = 0, attempt = 0;
  };

  // Ein geplanter Sendeauftrag enthält eine vollständige Kopie des Pakets.
  // at: frühester Sendezeitpunkt; expires: danach ist der Auftrag zu alt.
  struct Job {
    rfc::Packet packet;
    uint32_t at = 0, expires = 0;
    bool used = false;
  };
  static Job queue[QUEUE_SIZE];
  static Key cache[CACHE_SIZE];
  static uint8_t nextKey = 0;
  static uint32_t lastReportRelay = 0;
  static bool reportRelayed = false;
  static rfc::GatewayDistances gateway;

  // Vergleicht ausschließlich die Paketidentität, nicht die Nutzdaten oder Route.
  inline bool same(const Key& key, const rfc::Packet& packet) {
    return key.type == packet.type && key.source == packet.source &&
           key.destination == packet.destination && key.session == packet.session &&
           key.id == packet.id && key.attempt == packet.attempt;
  }

  // Abgelaufene Cache-Einträge zählen nicht mehr als bereits weitergeleitet.
  inline bool known(const rfc::Packet& packet) {
    for (const auto& key : cache) {
      if (!rfc::due(millis(), key.expires) && same(key, packet)) return true;
    }
    return false;
  }

  // Ringpuffer: Nach 64 Einträgen wird der älteste Platz erneut benutzt.
  // Erst nach erfolgreichem Einreihen aufrufen, sonst ginge ein Paket bei voller Queue verloren.
  inline void remember(const rfc::Packet& packet) {
    Key& key = cache[nextKey];
    nextKey = (nextKey + 1) % CACHE_SIZE;
    key.session = packet.session;
    key.id = packet.id;
    key.type = packet.type;
    key.source = packet.source;
    key.destination = packet.destination;
    key.attempt = packet.attempt;
    key.expires = millis() + (packet.type == rfc::JOIN ? rfc::REGISTRATION_ROUTE_MS : 420000);
  }

  // Die Registrierung nutzt diese Abfrage, um vorhandenen Mesh-Aufträgen Vorrang zu geben.
  inline bool busy() {
    bool pending = false;
    for (auto& job : queue) {
      if (job.used && rfc::due(millis(), job.expires)) job.used = false;
      if (job.used) pending = true;
    }
    return pending;
  }

  // Ein READ-Versuch soll nicht erneut eingereiht werden, während er noch auf Sendung wartet.
  inline bool queuedRead(uint32_t session, uint32_t id) {
    for (const auto& job : queue) {
      if (job.used && job.packet.type == rfc::READ && job.packet.source == NODE_ID &&
          job.packet.session == session && job.packet.id == id) return true;
    }
    return false;
  }

  // Kopiert ein Paket in die Queue; sendet noch nicht. Zufällige Verzögerung
  // reduziert gleichzeitige Weiterleitungen mehrerer Nachbarn, garantiert aber keine Kollisionsfreiheit.
  inline bool enqueue(const rfc::Packet& packet, uint32_t extraJitter = 0) {
    Job* slot = nullptr;
    for (auto& job : queue) {
      if (job.used && rfc::due(millis(), job.expires)) job.used = false;
      if (!job.used && !slot) slot = &job;
    }
    const bool report = packet.type == rfc::NEIGHBOR_REPORT;
    if (!slot && !report) {
      for (auto& job : queue) {
        if (job.packet.type == rfc::NEIGHBOR_REPORT) {
          slot = &job;
          break;
        }
      }
    }
    if (!slot) {
      event("mesh_queue_full", packet.id);
      return false;
    }
    slot->packet = packet;
    slot->used = true;
    const uint32_t now = millis();
    slot->at = now + cooldown() + 150 + esp_random() % 850 + extraJitter;
    const bool registration = packet.type == rfc::JOIN || packet.type == rfc::ASSIGN ||
                              packet.type == rfc::CONFIRM;
    const uint32_t lifetime = report ? rfc::NEIGHBOR_RELAY_MS :
                              (registration ? rfc::REGISTRATION_ROUTE_MS :
                               (packet.type == rfc::NAME_UPDATE ? rfc::NAME_UPDATE_MS : 330000));
    slot->expires = now + lifetime;
    return true;
  }

  // Aus loop(): genau einen sendebereiten Auftrag auswählen. Bestätigungen
  // haben Vorrang vor DATA. Die Sendepause bleibt zentral im Radio-Treiber.
  inline void poll() {
    if (!registered || !radioReady || cooldown()) return;
    Job* chosen = nullptr;
    for (auto& job : queue) {
      if (job.used && rfc::due(millis(), job.expires)) {
        job.used = false;
        event("mesh_expired", job.packet.id);
      }
      if (!job.used || !rfc::due(millis(), job.at)) continue;
      if (!chosen || chosen->packet.type == rfc::NEIGHBOR_REPORT ||
          (job.packet.type != rfc::NEIGHBOR_REPORT && job.packet.type != rfc::DATA &&
           chosen->packet.type == rfc::DATA)) chosen = &job;
    }
    if (!chosen) return;
    rfc::Packet packet = chosen->packet;
    chosen->used = false;
    if (packet.type == rfc::NEIGHBOR_REPORT) {
      const uint32_t queuedAt = chosen->expires - rfc::NEIGHBOR_RELAY_MS;
      // Include queue time and round up for airtime and subsecond precision.
      const uint32_t delayS = 1 + (millis() - queuedAt) / 1000;
      uint8_t length = 0;
      for (uint8_t i = 0; i < packet.length; i += rfc::NEIGHBOR_SAMPLE_SIZE) {
        const uint32_t age = packet.payload[i + 3] + delayS;
        if (age > rfc::NEIGHBOR_MAX_AGE_S) continue;
        memmove(packet.payload + length, packet.payload + i, rfc::NEIGHBOR_SAMPLE_SIZE);
        packet.payload[length + 3] = age;
        length += rfc::NEIGHBOR_SAMPLE_SIZE;
      }
      if (!length) return;
      packet.length = length;
    }
    const int result = transmitPacket(packet);
    if (packet.type == rfc::NEIGHBOR_REPORT) {
      lastReportRelay = millis();
      reportRelayed = true;
    }
    if (packet.type == rfc::POWER_RESULT && packet.source == NODE_ID)
      event(result == RADIOLIB_ERR_NONE ? "tx_power_reply_sent" : "tx_power_reply_failed", packet.id, result);
    onMeshTransmitted(packet, result);
    event(result == RADIOLIB_ERR_NONE ? "mesh_sent" : "mesh_tx_error", packet.id, result);
  }

  inline void forwardRegistration(const rfc::Packet& packet) {
    if (!registered) return;
    rfc::Packet out = packet;
    if (packet.type == rfc::JOIN) {
      if (!memcmp(packet.payload, deviceUid, 6) || known(packet) ||
          packet.routeLength >= rfc::MAX_REGISTRATION_RELAYS) return;
      for (uint8_t i = 0; i < packet.routeLength; ++i)
        if (packet.route[i] == NODE_ID) return;
      out.route[out.routeLength++] = NODE_ID;
      if (enqueue(out)) remember(packet);
      return;
    }
    if (packet.type == rfc::ASSIGN) {
      if (!packet.cursor || packet.route[packet.cursor - 1] != NODE_ID) return;
      --out.cursor;
    } else {
      if (packet.cursor == packet.routeLength || packet.route[packet.cursor] != NODE_ID) return;
      ++out.cursor;
    }
    enqueue(out);
  }

  // true = Paket hier vollständig behandelt (auch wenn verworfen).
  // false = lokaler Empfänger/anderer Pakettyp; RFCHandler soll weiterprüfen.
  inline bool forward(const rfc::Packet& packet) {
    if (packet.type == rfc::ACK || packet.type == rfc::READ || packet.type == rfc::RADIO_PONG ||
        packet.type == rfc::POWER_RESULT) {
      // Nur der adressierte Zwischenknoten darf den Rückweg-Cursor verkleinern.
      if (packet.route[packet.cursor] != NODE_ID || !packet.cursor || known(packet)) return true;
      rfc::Packet out = packet;
      --out.cursor;
      if (enqueue(out)) remember(packet);
      return true;
    }
    if (packet.type == rfc::READ_OK) {
      // Die Pi-Antwort läuft vorwärts, bis der ursprüngliche Leser erreicht ist.
      if (packet.route[packet.cursor] != NODE_ID) return true;
      if (packet.destination == NODE_ID) return false;
      if (known(packet) || packet.cursor + 1 >= packet.routeLength) return true;
      rfc::Packet out = packet;
      ++out.cursor;
      if (enqueue(out)) remember(packet);
      return true;
    }
    const bool report = packet.type == rfc::NEIGHBOR_REPORT;
    const bool routed = packet.type == rfc::MQTT_SN || packet.type == rfc::DATA || packet.type == rfc::NAME_UPDATE ||
                        packet.type == rfc::RADIO_PING || packet.type == rfc::POWER_SET;
    if (!report && (!routed || packet.destination == NODE_ID)) return false;
    if (!report && packet.type != rfc::MQTT_SN && packet.source != BRIDGE_ID) return true;
    uint32_t jitter = 0;
    if (report) {
      gateway.useNode(NODE_ID);
      const uint8_t previous = packet.route[packet.routeLength - 1];
      const uint32_t now = millis();
      // An overheard relay closer to the gateway can supersede a waiting copy.
      const auto sender = gateway.advertisedBy(previous, now);
      const auto local = gateway.best(now);
      if (sender.distance < local.distance) {
        for (auto& job : queue) {
          const auto& queued = job.packet;
          if (job.used && queued.type == packet.type && queued.source == packet.source &&
              queued.session == packet.session && queued.id == packet.id &&
              queued.routeLength <= packet.routeLength) {
            job.used = false;
            return true;
          }
        }
      }
      if (known(packet)) return true;
      jitter = gateway.relayDelay(sender, local) + esp_random() % 1000;
      if (reportRelayed && millis() - lastReportRelay < 15000) return true;
      if (cooldown() + jitter + 1000 >= rfc::NEIGHBOR_RELAY_MS) return true;
      for (const auto& job : queue) {
        if (job.used && job.packet.type == rfc::NEIGHBOR_REPORT &&
            !rfc::due(millis(), job.expires)) return true;
      }
    } else if (known(packet)) return true;
    // Eine bereits im Hinweg enthaltene Node darf kein zweites Mal weiterleiten.
    for (uint8_t i = 0; i < packet.routeLength; ++i) {
      if (packet.route[i] == NODE_ID) return true;
    }
    // Einen freien Routenplatz für den endgültigen Empfänger reservieren.
    if (packet.routeLength >= rfc::MAX_ROUTE - 1) return true;
    rfc::Packet out = packet;
    out.route[out.routeLength++] = NODE_ID;
    if (enqueue(out, jitter)) remember(packet);
    return true;
  }
}
