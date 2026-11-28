// RFCDisplay.h
#pragma once

#include "RFCState.h"
#include "RFCPowerDisplay.h"
#include <Fonts/TomThumb.h>

extern Adafruit_SSD1306 oled;
extern bool oledReady;

namespace rfcdisplay {
  inline const char* lineEnd(const char* start, const char* end, size_t columns) {
    const char* next = start;
    while (next != end && size_t(next - start) < columns && *next != '\n' && *next != '\r') {
      ++next;
    }
    return next;
  }

  inline const char* nextLine(const char* next, const char* end) {
    if (next != end && *next == '\r') {
      ++next;
      if (next != end && *next == '\n') ++next;
    } else if (next != end && *next == '\n') {
      ++next;
    }
    return next;
  }

  inline bool fitsFourRows(const char* start, const char* end, size_t columns) {
    for (int row = 0; row < 4 && start != end; ++row) {
      start = nextLine(lineEnd(start, end, columns), end);
    }
    return start == end;
  }
}

namespace rfcdisplay {
  inline void messageStatus(const char* status, const char* sentLabel, int16_t baseline) {
    int16_t x = 0;
    if (sentLabel) {
      oled.setCursor(0, baseline);
      oled.print(sentLabel);
      int16_t left, top;
      uint16_t width, height;
      oled.getTextBounds(status, 0, baseline, &left, &top, &width, &height);
      x = oled.width() - width - left;
    }
    oled.setCursor(x, baseline);
    oled.print(status);
  }
}

inline void displayText(const char* title, const char* text, const char* footer,
                        const char* sentLabel = nullptr) {
  if (!oledReady) return;

  const int16_t width = oled.width();
  constexpr int16_t headerLineY = 10;
  constexpr int16_t messageTopY = 13;

  oled.clearDisplay();
  oled.setFont();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextWrap(false);
  oled.setCursor(0, 0);

  // Kopfzeile: RFC V3 · Name
  if (hasStoredId && nodeName[0]) {
    const bool compact = (9 + strlen(nodeName)) * 6 > rfcpower::X;
    const int16_t baseline = compact ? 5 : 0;
    if (compact) oled.setFont(&TomThumb);

    oled.setCursor(0, baseline);
    oled.print("RFC V3 ");
    const int16_t dotX = oled.getCursorX();
    oled.fillRect(dotX + 1, 3, 2, 2, SSD1306_WHITE);
    oled.setCursor(dotX + (compact ? 4 : 6), baseline);
    if (!compact) oled.print(' ');
    oled.print(nodeName);
    oled.setFont();
  } else {
    if (strlen(title) * 6 > rfcpower::X) {
      oled.setFont(&TomThumb);
      oled.setCursor(0, 5);
    }
    oled.print(title);
    oled.setFont();
  }

  // Der Zeilenbedarf berücksichtigt auch explizite Umbrüche und Leerzeilen.
  const char* const end = text + strnlen(text, rfc::MAX_TEXT);
  const size_t normalColumns = width / 6;
  const size_t compactColumns = width / 4;
  const bool compactMessage = !rfcdisplay::fitsFourRows(text, end, normalColumns);
  const size_t columns = compactMessage ? compactColumns : normalColumns;
  const bool fiveRows = compactMessage && !rfcdisplay::fitsFourRows(text, end, columns);
  const int16_t firstBaseline = messageTopY + (compactMessage ? 5 : 0);
  const int16_t rowHeight = fiveRows ? 6 : 8;
  const int rows = fiveRows ? 5 : 4;
  if (compactMessage) oled.setFont(&TomThumb);

  const char* start = text;
  for (int row = 0; row < rows && start != end; ++row) {
    const char* const stop = rfcdisplay::lineEnd(start, end, columns);
    oled.setCursor(0, firstBaseline + row * rowHeight);
    while (start != stop) oled.write(static_cast<uint8_t>(*start++));
    start = rfcdisplay::nextLine(stop, end);
  }

  // Lesestatus mit Abstand zur unteren Trennlinie.
  oled.setFont(&TomThumb);
  rfcdisplay::messageStatus(footer, sentLabel, 51);
  oled.setFont();

  // Zwei freie Pixelreihen zwischen Trennlinie und Fußzeile.
  oled.setFont(&TomThumb);
  oled.setCursor(0, rfcpower::FOOTER_TOP_Y + 5);
  oled.print(deviceText);
  const uint8_t id = registered ? NODE_ID : (hasStoredId ? prefs.getUChar("node", 0) : 0);
  if (id) {
    oled.print("  ID: ");
    oled.print(id);
  }
  rfcpower::drawTxPower(oled);
  oled.drawFastHLine(0, headerLineY, width, SSD1306_WHITE);
  oled.drawFastHLine(0, rfcpower::FOOTER_LINE_Y, width, SSD1306_WHITE);
  rfcpower::draw(oled);
  oled.display();
}
