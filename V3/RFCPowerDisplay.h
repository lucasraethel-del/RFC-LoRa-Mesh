#pragma once
#include "RFCState.h"

namespace rfcpower {
  constexpr int X = 116;
  constexpr int UNKNOWN = -1;
  constexpr uint32_t INTERVAL_MS = 5000;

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

  inline uint32_t batteryMillivolts(uint8_t enable) {
    constexpr uint8_t ADC_CONTROL = 37;
    constexpr uint8_t ADC_INPUT = 1;
    pinMode(ADC_CONTROL, OUTPUT);
    digitalWrite(ADC_CONTROL, enable);
    delay(2);
    uint32_t sum = 0;
    for (int i = 0; i < 8; ++i) sum += analogReadMilliVolts(ADC_INPUT);
    pinMode(ADC_CONTROL, INPUT);

    // The 390k/100k divider scales the measured voltage by 4.9.
    return sum * 49 / 80;
  }

  inline int readIndicator() {
    // V3.2 enables sensing with HIGH, earlier V3 revisions use LOW.
    uint32_t mv = batteryMillivolts(HIGH);
    if (mv < 2800 || mv > 4350) mv = batteryMillivolts(LOW);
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
    if (indicator == UNKNOWN) {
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
