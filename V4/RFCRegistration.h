// RFCRegistration.h
// Verarbeitet Geräte-UID, zentrale ID-Zuweisung und deren Bestätigung.
// Zuständig für Registrierung, nicht für das Weiterleiten von Nutzdaten.

#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"

struct RegistrationRoute {
  uint32_t expires = 0;
  rfc::Packet join;
};
static RegistrationRoute registrationRoutes[32];

inline RegistrationRoute* findRegistrationRoute(const rfc::Packet& packet) {
  for (auto& entry : registrationRoutes) {
    if (!entry.join.id || rfc::due(millis(), entry.expires)) continue;
    if (entry.join.session == packet.session && entry.join.id == packet.id &&
        !memcmp(entry.join.payload, packet.payload, 6)) return &entry;
  }
  return nullptr;
}

// Bevorzugt innerhalb desselben Versuchs die kürzeste empfangene Route.
inline bool rememberRegistrationRoute(const rfc::Packet& join) {
  auto* entry = findRegistrationRoute(join);
  const bool duplicate = entry && entry->join.attempt == join.attempt;
  if (duplicate && entry->join.routeLength <= join.routeLength) return false;
  if (!entry) {
    entry = &registrationRoutes[0];
    for (auto& candidate : registrationRoutes) {
      if (!candidate.join.id || rfc::due(millis(), candidate.expires)) {
        entry = &candidate;
        break;
      }
      if (rfc::due(entry->expires, candidate.expires)) entry = &candidate;
    }
  }
  entry->join = join;
  entry->expires = millis() + rfc::REGISTRATION_ROUTE_MS;
  return !duplicate;
}

// Übernimmt eine vom Pi freigegebene ID-Zuweisung in eine begrenzte Warteschlange.
inline void queueAssignment(const char* text) {
  rfc::Packet p;
  uint32_t target=0,token=0;
  p.type=rfc::ASSIGN;
  p.source=1;
  p.destination=255;
  p.length=7;
  // Das optionale letzte Feld reicht bis zum Zeilenende und darf Doppelpunkte enthalten.
  if(!rfc::parseUid(text,p.payload) || !rfc::number(text,p.session,':') ||
  !rfc::number(text,p.id,':') || !rfc::number(text,target,':') || target<3 || target>254) {
    event("invalid_assignment");
    return;
  }
  const bool hasName = strchr(text, ':') != nullptr;
  if (!rfc::number(text, token, hasName ? ':' : '\0')) {
    event("invalid_assignment");
    return;
  }
  if (hasName) {
    const size_t length = strlen(text);
    if (length > rfc::MAX_NODE_NAME) {
      event("invalid_assignment");
      return;
    }
    memcpy(p.payload + 7, text, length);
    p.length += length ? length : 1;
  }
  if(token && (!pairingOpen() || token!=pairingEpoch)) {
    event("pairing_closed");
    return;
  }
  p.payload[6]=(uint8_t)target;
  if(!rfc::valid(p)) {
    event("invalid_assignment");
    return;
  }
  Assignment* slot=nullptr;
  for(auto& a:assignments) {
    if(a.used && rfc::due(millis(),a.expires)) a.used=false;
    if(a.used && !memcmp(a.packet.payload,p.payload,6)) {
      slot=&a;
      break;
    }
    if(!a.used && !slot) slot=&a;
  }
  if(!slot) {
    event("assignment_queue_full");
    return;
  }
  slot->epoch=token;
  slot->packet=p;
  slot->expires=millis()+60000;
  slot->used=true;
}

// Sendet höchstens eine noch gültige ID-Zuweisung und berücksichtigt die Sendepause.
inline void pollAssignments() {
  // Eine offene Nachrichtenbestätigung belegt den Funkkanal nicht.
  if (!radioReady || cooldown()) return;
  for(auto& a:assignments) {
    if(!a.used) continue;
    a.used=false;
    if(rfc::due(millis(),a.expires)) continue;
    if(a.epoch && (!pairingOpen() || a.epoch!=pairingEpoch)) continue;
    auto& packet = a.packet;
    if (const auto* entry = findRegistrationRoute(packet)) {
      const auto& join = entry->join;
      packet.routeLength = join.routeLength;
      packet.cursor = join.routeLength;
      memcpy(packet.route, join.route, join.routeLength);
      if (!rfc::valid(packet)) {
        event("invalid_assignment_route", packet.id);
        continue;
      }
    }
    int state=transmitPacket(packet);
    event(state==RADIOLIB_ERR_NONE ? "assignment_sent" : "assignment_tx_error",a.packet.id,state);
    return;
  }
}
