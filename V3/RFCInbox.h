#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"
#include "RFCInboxState.h"
#include "RFCMesh.h"
#include <esp_timer.h>
#include <stdlib.h>
#include <time.h>

// Posteingang, Benutzerbestätigung und LED-Anzeige sind hier zusammengefasst.
// ACK = technisch empfangen. READ = Nutzer hat PRG gedrückt.
// READ_OK = der Pi hat den Lesebeleg erfolgreich in MariaDB gespeichert.
namespace inbox {
  static uint32_t clockUtc = 0;
  static int64_t clockAt = 0;
  static bool showingSendTime = false;

  inline time_t utcNow() {
    return clockUtc ? clockUtc + (esp_timer_get_time() - clockAt) / 1000000 : 0;
  }

  inline void syncClock(uint32_t txUtc) {
    if (!txUtc || txUtc <= utcNow()) return;
    if (!clockUtc) {
      setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
      tzset();
    }
    clockUtc = txUtc;
    clockAt = esp_timer_get_time();
  }

  inline bool sentToday(uint32_t sentUtc, tm& sentLocal) {
    if (!sentUtc || !clockUtc) return false;
    const time_t sent = sentUtc;
    const time_t now = utcNow();
    tm today;
    return localtime_r(&sent, &sentLocal) && localtime_r(&now, &today) &&
           sentLocal.tm_year == today.tm_year && sentLocal.tm_yday == today.tm_yday;
  }


  // Liefert den Eintrag zur ursprünglichen Nachricht. session ist dabei die
  // Bridge-Sitzung der Nachricht, nicht die aktuelle Boot-Sitzung dieser V3.
  inline int find(uint32_t session, uint32_t id) {
    for (uint8_t i = 0; i < CAPACITY; ++i) {
      if (messages[i].state != State::Empty && messages[i].session == session &&
      messages[i].id == id) return i;
    }
    return -1;
  }

  inline uint8_t count(State state) {
    uint8_t result = 0;
    for (const auto& message : messages) if (message.state == state) ++result;
    return result;
  }

  // Eine neue Nachricht überschreibt keine ungelesene Nachricht. So bestätigt
  // ein Tastendruck immer den Text, den der Nutzer zuvor auf dem OLED sehen konnte.
  // Ist kein ungelesener Text übrig, wird der Status einer offenen Bestätigung gezeigt.
  inline void show() {
    if (pairing) return;
    shown = -1;
    const State priority[] = {
      State::Unread, State::Failed, State::Pending, State::Confirmed
    };
    for (State state : priority) {
      for (uint8_t i = 0; i < CAPACITY; ++i) {
        if (messages[i].state != state) continue;
        if (shown < 0 || messages[i].order < messages[shown].order) shown = i;
      }
      if (shown >= 0) break;
    }
    if (shown < 0) return;
    const Message& message = messages[shown];
    char sentLabel[16] = {};
    tm sentLocal;
    showingSendTime = sentToday(message.sentUtc, sentLocal);
    if (showingSendTime) strftime(sentLabel, sizeof(sentLabel), "Gesendet: %H:%M", &sentLocal);
    char unreadFooter[24];
    const char* footer = "Gelesen: Pi OK";
    if (message.state == State::Unread) {
      snprintf(unreadFooter, sizeof(unreadFooter), "%u ungelesen, PRG", count(State::Unread));
      footer = unreadFooter;
    }
    if (message.state == State::Pending) footer = "Warte auf Pi";
    if (message.state == State::Failed) footer = "PRG: erneut";
    displayText("RFC V3", message.text, footer, sentLabel);
  }

  // Speichert eine Nachricht und ihren bestätigbaren Rückweg. Bestätigte alte
  // Einträge dürfen ersetzt werden, ungelesene/offene dagegen niemals.
  // Bei vollem Posteingang wird kein Zustell-ACK erzeugt: Empfang ohne Speicherung
  // soll dem Pi nicht als erfolgreiche Zustellung vorgetäuscht werden.
  inline bool accept(const rfc::Packet& packet) {
    if (find(packet.session, packet.id) >= 0) return true;
    int slot = -1;
    for (uint8_t i = 0; i < CAPACITY; ++i) {
      if (messages[i].state == State::Empty) {
        slot = i;
        break;
      }
      if (messages[i].state == State::Confirmed &&
      (slot < 0 || messages[i].order < messages[slot].order)) slot = i;
    }
    if (slot < 0) {
      event("inbox_full", packet.id);
      return false;
    }
    Message& message = messages[slot];
    message = Message{};
    message.state = State::Unread;
    message.session = packet.session;
    message.id = packet.id;
    message.receivedAt = millis();
    message.sentUtc = packet.sentUtc;
    message.order = ++nextOrder;
    memcpy(message.text, packet.payload, packet.length);
    // Der Nullabschluss stammt aus der Initialisierung des kompletten Eintrags.
    if (packet.type == rfc::BROADCAST) {
      message.routeLength = 1;
      message.route[0] = packet.source;
    } else {
      message.routeLength = packet.routeLength;
      memcpy(message.route, packet.route, packet.routeLength);
    }
    message.route[message.routeLength++] = NODE_ID;
    show();
    return true;
  }

  // LED-Muster ohne delay(): Taster, Empfang und Weiterleitung bleiben bedienbar.
  // Langsam blinken = ungelesen; Doppelblitz = Bestätigung unterwegs;
  // Dauerlicht = Meldung nach drei Versuchen ohne Pi-Antwort; aus = alles bestätigt.
  inline void updateLed() {
    const uint32_t now = millis();
    const uint32_t phase = now % 1600;
    bool on = false;
    uint8_t duty = 255;
    if (count(State::Unread)) on = now % 1000 < 250;
    else if (count(State::Failed)) on = true;
    else if (count(State::Pending)) {
      on = phase < 100 || (phase >= 250 && phase < 350);
      duty = PENDING_LED_DUTY;
    }
    else if (successPulse && !rfc::due(now, successUntil)) on = true;
    else successPulse = false;
    static uint8_t previous = 0;
    const uint8_t output = on ? duty : 0;
    if (output != previous) {
      analogWrite(MESSAGE_LED_PIN, output);
      previous = output;
    }
  }
}

// Kurzer PRG-Druck bestätigt genau den sichtbaren Eintrag und schaltet danach
// zum nächsten ungelesenen Text. Lange Tastendrücke werden hier nie angeliefert.
inline void confirmDisplayedMessage() {
  if (!registered || pairing || inbox::shown < 0 || !oledReady) return;
  inbox::Message& message = inbox::messages[inbox::shown];
  if (message.state != inbox::State::Unread && message.state != inbox::State::Failed) return;
  if (message.attempt == 255) {
    event("read_attempt_limit", message.id);
    return;
  }
  if (message.state == inbox::State::Unread) message.readAfterMs = millis() - message.receivedAt;
  message.state = inbox::State::Pending;
  message.cycleAttempts = 0;
  message.retryAt = millis();
  event("read_pressed", message.id);
  inbox::show();
}

// Aufruf nach jeder tatsächlichen Mesh-Sendung. Für eigene Lesebelege beginnt
// erst jetzt die Antwortfrist; Warten in der TX-Queue zählt nicht als Antwortzeit.
inline void onMeshTransmitted(const rfc::Packet& packet, int result) {
  if (packet.type != rfc::READ || packet.source != NODE_ID) return;
  const int index = inbox::find(packet.session, packet.id);
  if (index < 0) return;
  const uint32_t window = packet.routeLength == 2 ? inbox::DIRECT_RETRY_MS : rfc::MESH_TIMEOUT_MS;
  auto& message = inbox::messages[index];
  message.attempt = packet.attempt;
  ++message.cycleAttempts;
  message.retryAt = millis() + window + esp_random() % inbox::RETRY_JITTER_MS;
  event(result == RADIOLIB_ERR_NONE ? "read_sent" : "read_tx_error", packet.id, result);
}

// Nur die vollständige, zum Posteingang passende Pi-Antwort darf die Meldung
// abschließen. Eine verspätete Antwort eines früheren Versuchs ist ebenfalls gültig.
inline bool handleReadOk(const rfc::Packet& packet) {
  if (packet.type != rfc::READ_OK) return false;
  if (packet.destination != NODE_ID || packet.cursor + 1 != packet.routeLength) return true;
  const int index = inbox::find(packet.session, packet.id);
  if (index < 0) return true;
  inbox::Message& message = inbox::messages[index];
  if ((message.state != inbox::State::Pending && message.state != inbox::State::Failed) ||
  packet.attempt > message.attempt || packet.routeLength != message.routeLength ||
  memcmp(packet.route, message.route, message.routeLength)) return true;
  message.state = inbox::State::Confirmed;
  // Ein späterer, bereits eingereihter Versuch ist jetzt überflüssig.
  for (auto& job : mesh::queue) {
    if (job.used && job.packet.type == rfc::READ && job.packet.source == NODE_ID &&
    job.packet.session == message.session && job.packet.id == message.id) job.used = false;
  }
  inbox::successPulse = true;
  inbox::successUntil = millis() + 400;
  event("read_confirmed", packet.id);
  inbox::show();
  return true;
}

// Regelmäßiger Aufruf aus loop(): LED aktualisieren und fällige Lesebelege planen.
// Pro Aufruf höchstens einen Versuch einreihen. Die eigentliche Übertragung mit
// Sendepause und Priorität übernimmt ausschließlich mesh::poll().
inline void pollInbox() {
  inbox::updateLed();
  if (!pairing && inbox::shown >= 0 && inbox::showingSendTime) {
    static uint32_t lastDateCheck = 0;
    const uint32_t now = millis();
    if (now - lastDateCheck >= 1000) {
      lastDateCheck = now;
      tm sentLocal;
      if (!inbox::sentToday(inbox::messages[inbox::shown].sentUtc, sentLocal)) inbox::show();
    }
  }
  if (!registered || !radioReady || pairing) return;
  for (auto& message : inbox::messages) {
    if (message.state != inbox::State::Pending ||
    !rfc::due(millis(), message.retryAt) || mesh::queuedRead(message.session, message.id)) continue;
    if (message.cycleAttempts >= inbox::AUTO_ATTEMPTS || message.attempt == 255) {
      message.state = inbox::State::Failed;
      event("read_unconfirmed", message.id);
      inbox::show();
      continue;
    }
    rfc::Packet packet;
    packet.type = rfc::READ;
    packet.source = NODE_ID;
    packet.destination = BRIDGE_ID;
    packet.session = message.session;
    packet.id = message.id;
    packet.attempt = message.attempt + 1;
    packet.routeLength = message.routeLength;
    memcpy(packet.route, message.route, message.routeLength);
    packet.cursor = packet.routeLength - 2;
    packet.length = 4;
    rfc::put32(packet.payload, message.readAfterMs);
    if (!mesh::enqueue(packet, esp_random() % rfc::ACK_JITTER_MS)) {
      message.retryAt = millis() + 1000;
    }
    return;
  }
}
