// RFCLED.h
// Nicht blockierende LED-Signalisierung
// fuer Raspberry-Pi-Dienstzustaende.

#pragma once
#include <Arduino.h>

namespace rfc {

  constexpr int WHITE_LED_PIN = 35;

  // -1: Keine externe rote LED vorhanden.
  // Spaeter durch einen freien GPIO ersetzen.
  constexpr int RED_LED_PIN = -1;

  constexpr uint32_t SHORT_BLINK_MS = 70;
  constexpr uint32_t SHORT_GAP_MS = 40;
  constexpr uint32_t ERROR_BLINK_MS = 350;
  constexpr uint32_t SIGNAL_GAP_MS = 200;

  enum LedSignal : uint8_t {
    SERVICE_ONLINE,
    SERVICE_OFFLINE
  };

  constexpr uint8_t LED_QUEUE_SIZE = 32;

  inline LedSignal ledQueue[LED_QUEUE_SIZE];
  inline uint8_t ledHead = 0;
  inline uint8_t ledTail = 0;

  inline bool signalActive = false;
  inline LedSignal currentSignal;
  inline uint8_t ledPhase = 0;
  inline uint32_t phaseStarted = 0;
  inline uint32_t phaseDuration = 0;

  inline void setLEDs(bool white, bool red) {

    // Ohne externe rote LED wird das Fehlersignal
    // ebenfalls ueber die weisse LED ausgegeben.
    digitalWrite(
      WHITE_LED_PIN,
      (white || (red && RED_LED_PIN < 0))
        ? HIGH : LOW
    );

    if (RED_LED_PIN >= 0)
      digitalWrite(RED_LED_PIN, red ? HIGH : LOW);
  }

  inline void initLED() {

    pinMode(WHITE_LED_PIN, OUTPUT);

    if (RED_LED_PIN >= 0)
      pinMode(RED_LED_PIN, OUTPUT);

    setLEDs(false, false);
  }

  inline void queueLEDSignal(LedSignal signal) {

    uint8_t next = (ledHead + 1) % LED_QUEUE_SIZE;

    if (next == ledTail)
      return;

    ledQueue[ledHead] = signal;
    ledHead = next;
  }

  inline void signalOnline() {
    queueLEDSignal(SERVICE_ONLINE);
  }

  inline void signalOffline() {
    queueLEDSignal(SERVICE_OFFLINE);
  }

  inline void pollLED() {

    const uint32_t now = millis();

    // Neues Signal aus der Warteschlange laden.
    if (!signalActive) {

      if (ledHead == ledTail)
        return;

      currentSignal = ledQueue[ledTail];
      ledTail = (ledTail + 1) % LED_QUEUE_SIZE;

      signalActive = true;
      ledPhase = 0;
      phaseStarted = now;

      if (currentSignal == SERVICE_ONLINE) {
        setLEDs(true, false);
        phaseDuration = SHORT_BLINK_MS;
      } else {
        setLEDs(false, true);
        phaseDuration = ERROR_BLINK_MS;
      }

      return;
    }

    if (now - phaseStarted < phaseDuration)
      return;

    phaseStarted = now;
    ++ledPhase;

    // Zwei kurze weisse Blinksignale.
    if (currentSignal == SERVICE_ONLINE) {

      switch (ledPhase) {

        case 1:
          setLEDs(false, false);
          phaseDuration = SHORT_GAP_MS;
          break;

        case 2:
          setLEDs(true, false);
          phaseDuration = SHORT_BLINK_MS;
          break;

        case 3:
          setLEDs(false, false);
          phaseDuration = SIGNAL_GAP_MS;
          break;

        default:
          signalActive = false;
          break;
      }

    // Ein laengeres rotes Fehlersignal.
    } else {

      if (ledPhase == 1) {
        setLEDs(false, false);
        phaseDuration = SIGNAL_GAP_MS;
      } else {
        signalActive = false;
      }
    }
  }

}

using rfc::initLED;

using rfc::pollLED;
