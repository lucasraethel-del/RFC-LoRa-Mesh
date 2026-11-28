// RFCBroadcast.h
// Verwaltet einen Broadcast-Auftrag und gezielte Nachsendungen an fehlende Empfänger.
// Der erste Versand ist direkt; gezielte DATA-Nachsendungen dürfen das Mesh nutzen.

#pragma once
#include "RFCPiStatus.h"
#include "RFCServices.h"
#include "RFCDisplay.h"

// Berechnet das Zeitfenster des direkten Broadcasts aus maximaler Sendezeit und ACK-Zufallsverzögerung.
inline uint32_t broadcastAckWindow() {
  // Restpause nach einem maximalen Frame, ACK-Jitter und Reserve.
  return txPause(rfc::MAX_FRAME) + rfc::ACK_JITTER_MS + 3000;
}
// Beendet den Auftrag und meldet noch fehlende Empfänger an den Pi.
inline void finishBroadcast(const char* reason) {
  Serial.printf("{\"type\":\"broadcast_done\",\"session\":%lu,\"id\":%lu,\"reason\":\"%s\",\"missing\":[",
  (unsigned long)broadcastJob.packet.session,(unsigned long)broadcastJob.packet.id,reason);
  bool comma=false;
  for(uint8_t i=0;i<broadcastJob.count;++i) if(!broadcastJob.acknowledged[i]) {
    Serial.printf("%s%u",comma?",":"",broadcastJob.nodes[i]);
    comma=true;
  }
  Serial.println("]}");
  broadcastJob.active=false;
  messageQueued=false;
  waitingAck=false;
  status("status");
}
// Prüft und startet einen neuen Broadcast mit expliziter Empfängerliste.
inline void startBroadcast(const char* text) {
  rfc::BroadcastState job;
  uint32_t expectedSession=0;
  // BCAST:<bridge-session>:<message-id>:<node,node,...>:<text>
  if(!rfc::number(text,expectedSession,':') || expectedSession!=sessionId ||
  !rfc::number(text,job.packet.id,':') || !job.parse(text)) {
    event("invalid_broadcast");
    return;
  }
  const size_t length=strlen(text);
  if(!length || length>rfc::MAX_TEXT) {
    event("invalid_length",job.packet.id);
    return;
  }
  job.packet.type=rfc::BROADCAST;
  job.packet.source=LOCAL_ID;
  job.packet.destination=255;
  job.packet.session=sessionId;
  job.packet.length=(uint8_t)length;
  memcpy(job.packet.payload,text,length);
  if(!rfc::valid(job.packet)) {
    event("invalid_broadcast",job.packet.id);
    return;
  }
  if(!radioReady) {
    event("radio_unavailable",job.packet.id);
    return;
  }
  if(messageQueued || waitingAck) {
    event("busy",job.packet.id);
    return;
  }
  if(seen.contains(LOCAL_ID,sessionId,job.packet.id)) {
    event("duplicate_id",job.packet.id);
    return;
  }
  seen.add(LOCAL_ID,sessionId,job.packet.id);
  broadcastJob=job;
  broadcastJob.active=true;
  messageQueued=true;
  status("status");
}

inline void transmitBroadcast() {
  auto& job = broadcastJob;
  job.packet.sentUtc = job.packet.txUtc = rfc::piUtcNow();
  const int result = transmitPacket(job.packet);
  if (result != RADIOLIB_ERR_NONE || !radioReady) {
    finishBroadcast("tx_error");
    return;
  }
  waitingAck = true;
  const uint32_t window = broadcastAckWindow();
  broadcastJob.deadline = millis() + window;
  Serial.printf("{\"type\":\"broadcast_sent\",\"node\":1,\"session\":%lu,\"id\":%lu,\"expected\":%u,\"window_ms\":%lu}\n",
  (unsigned long)sessionId,(unsigned long)job.packet.id,job.count,(unsigned long)window);
  char text[rfc::MAX_TEXT + 1] = {};
  memcpy(text, job.packet.payload, job.packet.length);
  displayText("Broadcast gesendet",text,"Sammle ACKs...");
  status("status");
}
// Ordnet ein ACK dem laufenden Auftrag zu und markiert genau diesen Empfänger als erreicht.
inline void confirmBroadcastRecipient(const rfc::Packet& p, const char* rssi, const char* snr) {
  if (!waitingAck || p.cursor != 0 || p.destination != LOCAL_ID ||
      p.session != broadcastJob.packet.session || p.id != broadcastJob.packet.id) return;
  const int index = broadcastJob.index(p.source);
  if (index < 0 || broadcastJob.acknowledged[index]) return;
  broadcastJob.acknowledged[index] = true;
  Serial.printf("{\"type\":\"broadcast_ack\",\"session\":%lu,\"id\":%lu,\"from\":%u,\"to\":1,\"rssi\":%s,\"snr\":%s}\n",
    (unsigned long)p.session, (unsigned long)p.id, p.source, rssi, snr);
  if (broadcastJob.complete()) finishBroadcast("complete");
}
inline void handleBroadcastAck(const rfc::Packet& p, float rssi, float snr) {
  if (p.type != rfc::ACK) return;
  char rssiText[16], snrText[16];
  snprintf(rssiText, sizeof(rssiText), "%.1f", rssi);
  snprintf(snrText, sizeof(snrText), "%.1f", snr);
  confirmBroadcastRecipient(p, rssiText, snrText);
}
// Prüft fällige Nachsendungen; sendet gezielt nur an noch unbestätigte Empfänger.
inline void pollBroadcast() {
  if(!broadcastJob.active || messageQueued) return;
  if(!radioReady) {
    finishBroadcast("radio_unavailable");
    return;
  }
  // ACK for the current retry allows advancing without another full timeout.
  if(broadcastJob.retryWaiting && broadcastJob.acknowledged[broadcastJob.current]) {
    broadcastJob.retryWaiting=false;
    broadcastJob.deadline=millis();
  }
  if(!rfc::due(millis(),broadcastJob.deadline)) return;
  broadcastJob.retryWaiting=false;
  int next=-1;
  for(uint8_t i=0;i<broadcastJob.count;++i)
  if(!broadcastJob.acknowledged[i] && broadcastJob.attempts[i]<rfc::BroadcastState::MAX_RETRIES) {
    next=i;
    break;
  }
  if(next<0) {
    finishBroadcast("retries_exhausted");
    return;
  }
  if(cooldown()) return;
  broadcastJob.current=(uint8_t)next;
  rfc::Packet retry=broadcastJob.packet;
  const uint32_t nowUtc = rfc::piUtcNow();
  if (nowUtc >= retry.sentUtc) retry.txUtc = nowUtc;
  retry.type=rfc::DATA;
  retry.destination=broadcastJob.nodes[next];
  ++broadcastJob.attempts[next];
  retry.attempt=broadcastJob.attempts[next];
  rfc::startRoute(retry);
  int result=transmitPacket(retry);
  Serial.printf("{\"type\":\"broadcast_retry\",\"session\":%lu,\"id\":%lu,\"to\":%u,\"attempt\":%u,\"code\":%d}\n",
  (unsigned long)retry.session,(unsigned long)retry.id,retry.destination,broadcastJob.attempts[next],result);
  broadcastJob.retryWaiting=true;
  broadcastJob.deadline=millis()+rfc::MESH_TIMEOUT_MS;
}
