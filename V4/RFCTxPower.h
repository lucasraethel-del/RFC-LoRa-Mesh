#pragma once
#include "RFCServices.h"

namespace txPower {
  struct Job {
    uint32_t id = 0, token = 0, deadline = 0;
    uint8_t target = 0, dbm = 0;
    bool sent = false;
  };
  static Job jobs[8];
  static uint32_t nextId = 0;

  inline void report(const Job& job, const char* state) {
    Serial.printf("{\"type\":\"tx_power\",\"target\":%u,\"dbm\":%u,\"token\":%lu,\"state\":\"%s\"}\n",
                  job.target, job.dbm, (unsigned long)job.token, state);
  }

  inline Job* find(uint8_t target) {
    for (auto& job : jobs) if (job.target == target) return &job;
    return nullptr;
  }

  inline void start(const char* args) {
    uint32_t target, dbm, token = 0;
    if (!rfc::number(args, target, ':') || target > 254 || !rfc::radioNode(target)) {
      event("invalid_tx_power");
      return;
    }
    // Optionaler Dashboard-Token. Bestehende zweifeldrige Befehle bleiben gültig.
    const bool tagged = strchr(args, ':') != nullptr;
    if (!rfc::number(args, dbm, tagged ? ':' : 0) || dbm > rfc::MAX_TX_DBM ||
        (tagged && (!rfc::number(args, token, 0) || !token))) {
      event("invalid_tx_power");
      return;
    }
    Job job;
    job.target = target;
    job.dbm = dbm;
    job.token = token;
    if (!radioReady) { report(job, "radio_error"); return; }
    if (target == BRIDGE_ID) {
      report(job, setTransmitPower(dbm) ? "applied" : "radio_error");
      return;
    }
    if (find(target)) { report(job, "busy"); return; }
    Job* slot = find(0);
    if (!slot) { report(job, "queue_full"); return; }
    if (++nextId == 0) ++nextId;
    job.id = nextId;
    job.deadline = millis() + rfc::MESH_TIMEOUT_MS;
    *slot = job;
    report(job, "queued");
  }

  inline void cancel(const char* args) {
    uint32_t target, token;
    if (!rfc::number(args, target, ':') || target > 254 || !rfc::fieldNode(target) ||
        !rfc::number(args, token, 0)) {
      event("invalid_tx_power");
      return;
    }
    Job* job = find(target);
    if (job && (!token || token == job->token)) {
      report(*job, job->sent ? "cancelled_sent" : "cancelled_queued");
      *job = Job{};
    } else {
      Job missing;
      missing.target = target;
      missing.token = token;
      report(missing, "no_job");
    }
  }

  inline void poll() {
    for (auto& job : jobs) {
      if (!job.target) continue;
      if (rfc::due(millis(), job.deadline)) {
        report(job, job.sent ? "timeout" : "queue_timeout");
        job = Job{};
        continue;
      }
      if (job.sent || cooldown() || messageQueued || waitingAck || broadcastJob.active) continue;
      rfc::Packet packet;
      packet.type = rfc::POWER_SET;
      packet.source = BRIDGE_ID;
      packet.destination = job.target;
      packet.session = sessionId;
      packet.id = job.id;
      packet.length = 1;
      packet.payload[0] = job.dbm;
      rfc::startRoute(packet);
      if (transmitPacket(packet) != RADIOLIB_ERR_NONE) {
        report(job, "radio_error");
        job = Job{};
      } else {
        job.sent = true;
        job.deadline = millis() + rfc::MESH_TIMEOUT_MS;
        report(job, "sent");
      }
      return;
    }
  }

  inline void receive(const rfc::Packet& p) {
    Job* job = find(p.source);
    if (!job || !job->sent || p.cursor || p.session != sessionId || p.id != job->id) return;
    report(*job, p.payload[0] == job->dbm ? "applied" : "radio_error");
    *job = Job{};
  }
}
