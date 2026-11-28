// RFCSerial.h
// Liest zeilenweise USB-Kommandos und prüft sie vor der Ausführung.
// Eine Zeile endet mit Newline; ungültige oder überlange Eingaben werden verworfen.

#pragma once
#include "RFCServices.h"
#include "RFCRadioPing.h"
#include "RFCDisplay.h"
#include "RFCReadReceipts.h"
#include "RFCBroadcast.h"
#include "RFCPiStatus.h"
#include "RFCNameUpdate.h"

// Verarbeitet eine vollständige, nullterminierte Befehlszeile.
inline void command(const char* line) {
  if (!strncmp(line, "SN:", 3)) { snTransport::push(line + 3); return; }
  if (!strcmp(line, "EXAMPLE")) {
    event("example_ready");
    return;
  }
  if (!strncmp(line, "READOK:", 7)) {
    receipts::approve(line + 7);
    return;
  }
  if (!strncmp(line,"BCAST:",6)) {
    startBroadcast(line+6);
    return;
  }
  if (!strncmp(line, "NAME:", 5)) {
    names::queue(line + 5);
    return;
  }
  if (!strncmp(line,"ASSIGN:",7)) {
    queueAssignment(line+7);
    return;
  }
  if (!strncmp(line, "OLED:", 5)) {
    const char* text = line + 5;
    const size_t length = strlen(text);
    if (!length || length > rfc::MAX_TEXT) {
      event("invalid_length");
      return;
    }
    for (size_t i = 0; i < length; ++i) {
      if ((uint8_t)text[i] < 32 || (uint8_t)text[i] > 126) {
        event("ascii_only");
        return;
      }
    }
    if (!oledReady) {
      event("oled_unavailable");
      return;
    }
    displayText("Nachricht vom Pi", text, "Lokale Anzeige / V4");
    event("oled_updated");
    return;
  }
  if (!strncmp(line, "TXCANCEL:", 9)) { txPower::cancel(line + 9); return; }
  if (!strncmp(line, "TXPOWER:", 8)) { txPower::start(line + 8); return; }
  if (!strncmp(line, "RPING:", 6)) { radioPing::start(line + 6); return; }
  if (!strcmp(line, "PING")) {
    event("pong");
    return;
  }
  if (!strcmp(line, "STATUS") || !strcmp(line, "INFO")) {
    status("status");
    return;
  }
// Service-Heartbeat vom Raspberry Pi verarbeiten.
  if (rfc::handlePiStatus(line)) {
    return;
  }

  uint32_t destination = NODE_ID, id = 0;
  const char* text = nullptr;
  if (!strncmp(line, "MSG:", 4)) {
    text = line + 4;
    do {
      if (++sequenceId == 0) ++sequenceId;
    }
    while (seen.contains(LOCAL_ID, sessionId, sequenceId));
    id = sequenceId;
  } else if (!strncmp(line, "SEND:", 5)) {
    text = line + 5;
    if (!rfc::number(text, destination, ':') || !rfc::number(text, id, ':')) {
      event("invalid_command");
      return;
    }
  } else {
    event("unknown_command");
    return;
  }
  if (destination < 3 || destination > 254 || !id) {
    event("invalid_target_or_id", id);
    return;
  }
  const size_t length = strlen(text);
  if (!length || length > rfc::MAX_TEXT) {
    event("invalid_length", id);
    return;
  }
  rfc::Packet p;
  p.type = rfc::DATA;
  p.source = LOCAL_ID;
  p.destination = (uint8_t)destination;
  p.session = sessionId;
  p.id = id;
  p.length = (uint8_t)length;
  memcpy(p.payload, text, length);
  rfc::startRoute(p);
  if (!rfc::valid(p)) {
    event("ascii_only", id);
    return;
  }
  if (!radioReady) {
    event("radio_unavailable", id);
    return;
  }
  if (messageQueued || waitingAck) {
    event("busy", id);
    return;
  }
  if (seen.contains(LOCAL_ID, sessionId, id)) {
    event("duplicate_id", id);
    return;
  }
  seen.add(LOCAL_ID, sessionId, id);
  pending = p;
  messageQueued = true;
  status("status");
}

// Ein Bedienauftrag passt in einen Warteplatz. Die ACK-Frist beginnt nach TX.
inline void pollMessage() {
  if (!messageQueued || cooldown()) return;
  messageQueued = false;
  if (!radioReady) {
    if (broadcastJob.active) finishBroadcast("radio_unavailable");
    else event("radio_unavailable", pending.id);
    return;
  }
  if (broadcastJob.active) {
    transmitBroadcast();
    return;
  }
  char text[rfc::MAX_TEXT + 1] = {};
  memcpy(text, pending.payload, pending.length);
  pending.sentUtc = pending.txUtc = rfc::piUtcNow();
  const int result = transmitPacket(pending);
  if (result != RADIOLIB_ERR_NONE || !radioReady) {
    event("tx_error", pending.id, result);
    displayText("Funkfehler", text, "USB Debug pruefen");
    return;
  }
  sentAt = millis();
  waitingAck = true;
  event("sent", pending.id);
  displayText("Gesendet an V3", text, "Warte auf ACK...");
}

// Liest pro Aufruf höchstens 256 Zeichen, damit andere Aufgaben in loop() ebenfalls Zeit erhalten.
inline void pollSerial() {
  for (int i = 0; i < 256 && Serial.available(); ++i) {
    const char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (inputInvalid) event("invalid_serial_line");
      else if (inputLength) {
        inputLine[inputLength] = 0;
        command(inputLine);
      }
      inputLength = 0;
      inputInvalid = false;
    } else if (!inputInvalid) {
      if (c && inputLength < sizeof(inputLine) - 1) inputLine[inputLength++] = c;
      else inputInvalid = true;
    }
  }
}
