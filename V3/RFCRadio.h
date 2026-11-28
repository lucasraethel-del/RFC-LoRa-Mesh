// RFCRadio.h
// Einziger Zugang zur LoRa-Hardware: Empfang, Paketprüfung, Senden und Sendepause.
// ISR setzt nur ein Flag; die eigentliche Verarbeitung geschieht später in loop().

#pragma once
#include "RFCServices.h"

void IRAM_ATTR onRadioInterrupt() {
  receivedFlag = true;
}

// Liefert die verbleibende Sendepause in Millisekunden; 0 bedeutet sendebereit.
inline uint32_t cooldown() {
  if (!txCooling) return 0;
  const uint32_t now = millis();
  if (rfc::due(now, nextTxAt)) {
    txCooling = false;
    return 0;
  }
  return nextTxAt - now;
}

// Startet den Empfang erneut und löscht das Interrupt-Flag vor dem nächsten Paket.
inline void beginReceive() {
  receivedFlag = false;
  const int state = radio.startReceive();
  if (state != RADIOLIB_ERR_NONE) {
    radioReady = false;
    event("rx_start_error", 0, state);
  }
}

static Preferences powerPrefs;
static bool powerPrefsReady = false;

inline void loadTransmitPower() {
  powerPrefsReady = powerPrefs.begin("rfc-radio", false);
  if (!powerPrefsReady) return;
  const uint8_t saved = powerPrefs.getUChar("tx-dbm", RF_POWER_DBM);
  if (saved <= rfc::MAX_TX_DBM) activeTxDbm = saved;
}

inline bool setTransmitPower(uint8_t dbm) {
  if (!radioReady || !powerPrefsReady || dbm > rfc::MAX_TX_DBM) return false;
  if (dbm == activeTxDbm) return true;
  int result = radio.standby();
  if (result == RADIOLIB_ERR_NONE) result = radio.setOutputPower(dbm);
  if (result == RADIOLIB_ERR_NONE) {
    if (powerPrefs.putUChar("tx-dbm", dbm) == 1) activeTxDbm = dbm;
    else {
      // Bei einem Speicherfehler den bisherigen Laufzeitwert wiederherstellen.
      if (radio.setOutputPower(activeTxDbm) != RADIOLIB_ERR_NONE) radioReady = false;
      if (radioReady) beginReceive();
      return false;
    }
  }
  beginReceive();
  return result == RADIOLIB_ERR_NONE && radioReady;
}

constexpr uint32_t MIN_TX_PAUSE_MS = 5000;

inline uint32_t txPause(size_t size) {
  // RadioLib liefert Mikrosekunden. Nach Ende der Aussendung mindestens
  // 99-mal die Airtime warten und mindestens fünf Sekunden RX einhalten.
  const uint32_t offMs = (radio.getTimeOnAir(size) * 99ULL + 999) / 1000 + 10;
  return offMs < MIN_TX_PAUSE_MS ? MIN_TX_PAUSE_MS : offMs;
}

// Kodiert und sendet genau ein Paket. Danach wird auch bei TX-Fehlern die Sendepause gesetzt.
inline int transmitPacket(const rfc::Packet& p) {
  constexpr int TX_NOT_READY = -998;
  if (!radioReady || cooldown()) return TX_NOT_READY;
  uint8_t frame[rfc::MAX_FRAME];
  const size_t size = rfc::encode(p, frame);
  if (!size) return -999;
  const uint32_t offMs = txPause(size);
  const int state = radio.transmit(frame, size);
  nextTxAt = millis() + offMs;
  txCooling = true;
  beginReceive();
  return state;
}

// Liest ein per Interrupt angekündigtes Paket und übergibt ausschließlich gültige Pakete an den Dispatcher.
inline void pollRadio() {
  if (!radioReady || !receivedFlag) return;
  receivedFlag = false;
  uint8_t frame[255];
  const size_t size = radio.getPacketLength();
  if (size == 0 || size > sizeof(frame)) {
    beginReceive();
    return;
  }
  const int state = radio.readData(frame, size);
  const float rssi = radio.getRSSI(), snr = radio.getSNR();
  beginReceive();
  if (state != RADIOLIB_ERR_NONE) {
    event("rx_error", 0, state);
    return;
  }
  rfc::Packet p;
  if (rfc::decode(frame, size, p)) handlePacket(p, rssi, snr);
}
