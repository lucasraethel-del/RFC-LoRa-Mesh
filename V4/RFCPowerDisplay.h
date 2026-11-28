#pragma once
#include "RFCState.h"
#include "RFCPiStatus.h"
#if !ARDUINO_USB_MODE
#include <tusb.h>
#endif

namespace rfcpower {
  constexpr int X = 116;
  constexpr int UNKNOWN = -1;
  constexpr int USB = -2;
  constexpr uint32_t INTERVAL_MS = 5000;
  constexpr uint8_t ADC_ENABLE = HIGH;

  constexpr int FOOTER_LINE_Y = 54;
  constexpr int FOOTER_TOP_Y = 57;
  constexpr int TX_WIDTH = 36; // "10 dBm" in der 6-Pixel-Standardschrift
  inline int displayedTxDbm = UNKNOWN;

  inline void drawTxPower(Adafruit_SSD1306& display) {
    char label[8];
    snprintf(label, sizeof(label), "%u dBm", unsigned(activeTxDbm));
    display.setFont();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setTextWrap(false);
    display.fillRect(display.width() - TX_WIDTH, FOOTER_TOP_Y, TX_WIDTH, 7, SSD1306_BLACK);
    display.setCursor(display.width() - 6 * strlen(label), FOOTER_TOP_Y);
    display.print(label);
    displayedTxDbm = activeTxDbm;
  }

  inline int indicator = UNKNOWN;
  inline bool visible = false;
  inline uint32_t lastSample = 0;

  inline int readIndicator() {
    // USB data presence is available without a VBUS sense pin.
    #if ARDUINO_USB_MODE
    if (Serial.isPlugged() || rfc::piReachable()) return USB;
    #else
    if (tud_mounted() || rfc::piReachable()) return USB;
    #endif
    constexpr uint8_t ADC_CONTROL = 37;
    constexpr uint8_t ADC_INPUT = 1;
    pinMode(ADC_CONTROL, OUTPUT);
    digitalWrite(ADC_CONTROL, ADC_ENABLE);
    delay(2);
    uint32_t sum = 0;
    for (int i = 0; i < 8; ++i) sum += analogReadMilliVolts(ADC_INPUT);
    pinMode(ADC_CONTROL, INPUT);

    // The 390k/100k divider scales the measured voltage by 4.9.
    const uint32_t mv = sum * 49 / 80;
    if (mv < 2800 || mv > 4350) return UNKNOWN;
    return (mv >= 3550) + (mv >= 3750) + (mv >= 3950) + (mv >= 4150);
  }

  inline void draw(Adafruit_SSD1306& display) {
    if (!visible) {
      indicator = readIndicator();
      lastSample = millis();
      visible = true;
    }

    display.fillRect(X, 0, 12, 8, SSD1306_BLACK);
    if (indicator == USB) {
      display.drawFastVLine(X + 3, 0, 3, SSD1306_WHITE);
      display.drawFastVLine(X + 7, 0, 3, SSD1306_WHITE);
      display.fillRect(X + 2, 3, 7, 3, SSD1306_WHITE);
      display.drawFastVLine(X + 5, 6, 2, SSD1306_WHITE);
    } else if (indicator == UNKNOWN) {
      display.drawChar(X + 4, 0, '?', SSD1306_WHITE, SSD1306_BLACK, 1);
    } else {
      display.drawRect(X, 0, 11, 8, SSD1306_WHITE);
      display.drawFastVLine(X + 11, 2, 4, SSD1306_WHITE);
      for (int i = 0; i < indicator; ++i) {
        display.drawFastVLine(X + 2 + 2 * i, 2, 4, SSD1306_WHITE);
      }
    }
  }

  inline void poll(Adafruit_SSD1306& display) {
    if (!visible) return;
    if (displayedTxDbm != activeTxDbm) {
      drawTxPower(display);
      display.display();
    }
    if (millis() - lastSample < INTERVAL_MS) return;
    lastSample = millis();
    const int current = readIndicator();
    if (current == indicator) return;
    indicator = current;
    draw(display);
    display.display();
  }
}
