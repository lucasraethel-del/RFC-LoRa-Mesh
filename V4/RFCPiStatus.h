// RFCPiStatus.h
// Ueberwachung der Raspberry-Pi-Dienste.

#pragma once

#include <Arduino.h>
#include <esp_timer.h>
#include "RFCProtocol.h"
#include <string.h>
#include "RFCLED.h"

namespace rfc {

  constexpr uint32_t PI_TIMEOUT_MS = 15000;

  struct PiServiceState {

    bool received = false;
    bool nodeRed = false;
    bool mqtt = false;
    bool database = false;

    bool timeoutSignaled = false;

    uint32_t lastHeartbeat = 0;
  };

  inline PiServiceState piServices;
  inline uint32_t piUtc = 0;
  inline int64_t piUtcAt = 0;

  inline uint32_t piUtcNow() {
    return piUtc ? piUtc + (esp_timer_get_time() - piUtcAt) / 1000000 : 0;
  }

  // Prueft die Erreichbarkeit des Pi-Heartbeats.
  inline bool piReachable() {

    return piServices.received &&
           millis() - piServices.lastHeartbeat
             < PI_TIMEOUT_MS;
  }

  // Prueft die Verfuegbarkeit aller Dienste.
  inline bool piReady() {

    return piReachable() &&
           piServices.nodeRed &&
           piServices.mqtt &&
           piServices.database;
  }

  // Vergleicht alten und neuen Dienststatus.
  inline void checkServiceChange(
    bool oldState,
    bool newState,
    bool wasReachable
  ) {

    // Dienst wurde neu verfuegbar.
    if (newState && (!oldState || !wasReachable)) {
      signalOnline();
    }

    // Zuvor erreichbarer Dienst ist ausgefallen.
    else if (wasReachable && oldState && !newState) {
      signalOffline();
    }
  }

  // Erkennt den Verlust des Heartbeats.
  inline void pollPiConnection() {

    if (piServices.received &&
        !piReachable() &&
        !piServices.timeoutSignaled) {

      signalOffline();

      // Verhindert wiederholte Fehlersignale.
      piServices.timeoutSignaled = true;
    }
  }

  // Verarbeitet serielle Service-Heartbeats.
  inline bool handlePiStatus(const char* line) {

    if (strncmp(line, "PI:SVC:", 7) != 0)
      return false;

    int n, m, d;
    unsigned long utc = 0;

    if (sscanf(line + 7, "%d,%d,%d,%lu", &n, &m, &d, &utc) < 3)
      return true;

    if (n < 0 || n > 1 ||
        m < 0 || m > 1 ||
        d < 0 || d > 1)
      return true;

    // Eventuellen Timeout vor der Aktualisierung erkennen.
    pollPiConnection();

    const bool wasReachable = piReachable();

    checkServiceChange(
      piServices.nodeRed,
      n == 1,
      wasReachable
    );

    checkServiceChange(
      piServices.mqtt,
      m == 1,
      wasReachable
    );

    checkServiceChange(
      piServices.database,
      d == 1,
      wasReachable
    );

    piServices.nodeRed = n == 1;
    piServices.mqtt = m == 1;
    piServices.database = d == 1;

    if (utc >= 1577836800UL && utc <= UINT32_MAX) {
      piUtc = utc;
      piUtcAt = esp_timer_get_time();
    }
    piServices.lastHeartbeat = millis();
    piServices.received = true;
    piServices.timeoutSignaled = false;

    return true;
  }

  // Gesamtstatus des Raspberry Pi.
  inline const char* piStatusText() {

    if (!piServices.received)
      return "WAITING";

    if (!piReachable())
      return "OFFLINE";

    if (!piReady())
      return "STARTING";

    return "ONLINE";
  }

  // Status eines einzelnen Dienstes.
  inline const char* piServiceText(bool active) {

    if (!piReachable())
      return "---";

    return active ? "OK" : "OFF";
  }

}

using rfc::pollPiConnection;
