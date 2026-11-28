#pragma once
#include "RFCServices.h"

// Brücke zwischen Funk-Lesebeleg und Pi-Datenbank. READ_OK wird niemals allein
// aufgrund des Funkempfangs erzeugt, sondern erst nach dem seriellen READOK-Befehl
// des Pi. Dieser Befehl darf nur aus dem erfolgreichen Datenbankpfad kommen.
namespace receipts {
  constexpr uint8_t CAPACITY = 8;
  struct Pending {
    rfc::Packet read;
    uint32_t expires = 0;
    bool used = false, approved = false;
  };
  static Pending entries[CAPACITY];

  inline bool busy() {
    for (const auto& entry : entries) if (entry.used && entry.approved) return true;
    return false;
  }

  // Funkbeleg unabhängig von waitingAck verarbeiten: Ein Leser kann eine Nachricht
  // auch lange nach ihrer ursprünglichen Zustellung bestätigen.
  inline bool receive(const rfc::Packet& packet, float rssi, float snr) {
    if (packet.type != rfc::READ) return false;
    if (packet.destination != LOCAL_ID || packet.cursor != 0) return true;
    Pending* slot = nullptr;
    for (auto& entry : entries) {
      if (entry.used && rfc::due(millis(), entry.expires)) entry.used = false;
      if (entry.used && entry.read.source == packet.source &&
      entry.read.session == packet.session && entry.read.id == packet.id) {
        // Ein später mitgehörter alter Versuch darf einen neueren nicht verdrängen.
        if (packet.attempt < entry.read.attempt ||
            (packet.attempt == entry.read.attempt && entry.approved)) return true;
        slot = &entry;
        break;
      }
      if (!entry.used && !slot) slot = &entry;
    }
    if (!slot) {
      event("read_queue_full", packet.id);
      return true;
    }
    slot->read = packet;
    slot->used = true;
    slot->approved = false;
    slot->expires = millis() + 420000;
    Serial.printf("{\"type\":\"read\",\"id\":%lu,\"session\":%lu,\"from\":%u,\"to\":1,\"attempt\":%u,\"read_after_ms\":%lu,\"rssi\":%.1f,\"snr\":%.1f,\"hops\":%u,\"route\":[",
    (unsigned long)packet.id, (unsigned long)packet.session, packet.source, packet.attempt,
    (unsigned long)rfc::get32(packet.payload), rssi, snr, packet.routeLength - 1);
    for (uint8_t i = 0; i < packet.routeLength; ++i) Serial.printf("%s%u", i ? "," : "", packet.route[i]);
    Serial.println("]}");
    return true;
  }

  // Format: READOK:<Node-ID>:<ursprüngliche Bridge-Session>:<Nachrichten-ID>:<Versuch>
  // Es wird nur ein zuvor tatsächlich empfangener, noch gespeicherter Beleg bestätigt.
  inline void approve(const char* text) {
    uint32_t node = 0, session = 0, id = 0, attempt = 0;
    if (!rfc::number(text, node, ':') || !rfc::number(text, session, ':') ||
    !rfc::number(text, id, ':') || !rfc::number(text, attempt, '\0') ||
    node < 3 || node > 254 || !session || !id || !attempt || attempt > 255) {
      event("invalid_read_approval");
      return;
    }
    for (auto& entry : entries) {
      if (entry.used && !rfc::due(millis(), entry.expires) && entry.read.source == node &&
      entry.read.session == session && entry.read.id == id && entry.read.attempt == attempt) {
        entry.approved = true;
        completeFromRead(entry.read);
        return;
      }
    }
    event("read_approval_not_pending", id);
  }

  // Maximal eine Rückmeldung senden. Derselbe Radio-Treiber wie bei DATA sorgt
  // auch hier dafür, dass die bestehende Sendepause eingehalten wird.
  inline void poll() {
    if (!radioReady || cooldown()) return;
    for (auto& entry : entries) {
      if (entry.used && rfc::due(millis(), entry.expires)) entry.used = false;
      if (!entry.used || !entry.approved) continue;
      rfc::Packet reply = entry.read;
      reply.type = rfc::READ_OK;
      reply.source = LOCAL_ID;
      reply.destination = entry.read.source;
      reply.cursor = 1;
      reply.length = 0;
      const int result = transmitPacket(reply);
      if (result == RADIOLIB_ERR_NONE) entry.used = false;
      event(result == RADIOLIB_ERR_NONE ? "read_ok_sent" : "read_ok_tx_error", reply.id, result);
      return;
    }
  }
}

inline void pollReceipt() {
  receipts::poll();
}
