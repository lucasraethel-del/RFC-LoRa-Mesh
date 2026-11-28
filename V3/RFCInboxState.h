#pragma once
#include "RFCProtocol.h"

// Nachrichten bleiben bis zur Lesebestätigung in einem begrenzten RAM-Posteingang.
// Ein Neustart löscht diesen Posteingang; in MariaDB gespeicherte Belege bleiben erhalten.
namespace inbox {
  constexpr uint8_t CAPACITY = 8;
  constexpr uint8_t AUTO_ATTEMPTS = 3;
  constexpr uint32_t DIRECT_RETRY_MS = 100000;
  constexpr uint32_t RETRY_JITTER_MS = 12000;

  enum class State : uint8_t {
    Empty, Unread, Pending, Confirmed, Failed
  };

  struct Message {
    State state = State::Empty;
    uint32_t session = 0, id = 0, receivedAt = 0, readAfterMs = 0;
    uint32_t sentUtc = 0;
    uint32_t retryAt = 0, order = 0;
    uint8_t routeLength = 0, route[rfc::MAX_ROUTE] = {};
    uint8_t attempt = 0, cycleAttempts = 0;
    char text[rfc::MAX_TEXT + 1] = {};
  };

  // Nur aus der .ino eingebunden; daher genau eine Instanz je Firmware.
  static Message messages[CAPACITY];
  static int shown = -1;
  static uint32_t nextOrder = 0, successUntil = 0;
  static bool successPulse = false;
}
