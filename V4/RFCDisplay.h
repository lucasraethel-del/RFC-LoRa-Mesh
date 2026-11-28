// RFCDisplay.h
// Gemeinsame OLED-Ausgabe: Titel oben, Nachricht in der Mitte, Status unten.
// Bei fehlendem Display kehrt die Funktion zurück, ohne Funk und Hauptschleife zu blockieren.

#pragma once
#include "RFCState.h"
#include "RFCPowerDisplay.h"
#include "RFCPiStatus.h"
#include "rfc_logo_bitmap.h"
#include <Fonts/TomThumb.h>

extern Adafruit_SSD1306 oled;
extern bool oledReady;

namespace rfcdisplay {
  constexpr uint32_t SPLASH_MS = 5000;
  constexpr uint32_t ONLINE_HOLD_MS = 3000;

  enum class Screen { Messages, Splash, PiStatus, PiOnline };

  static Screen screen = Screen::Messages;
  static uint32_t screenStarted = 0;
  static uint8_t lastPiState = 0;

  // Die aktuellste Meldung bleibt auch während der Statusanzeige verfügbar.
  static char messageTitle[22] = {};
  static char messageText[rfc::MAX_TEXT + 1] = {};
  static char messageFooter[22] = {};
  static bool messagePending = false;
}

inline void showSplash() {
  if (!oledReady) return;

  oled.clearDisplay();
  oled.drawXBitmap(0, 0, RFC_logo_bits, RFC_logo_width, RFC_logo_height,
                   SSD1306_WHITE);
  oled.display();
  rfcdisplay::screenStarted = millis();
  rfcdisplay::screen = rfcdisplay::Screen::Splash;
  rfcpower::visible = false;
  // Beim normalen Start folgt der Nachrichtenbildschirm. Startfehler bleiben abrufbar.
  rfcdisplay::messagePending = !radioReady;
}

inline void drawBridgeFooter(const char* status) {
  oled.drawFastHLine(0, rfcpower::FOOTER_LINE_Y, oled.width(), SSD1306_WHITE);
  const bool compact = strlen(status) * 6 > oled.width() - rfcpower::TX_WIDTH - 2;
  if (compact) oled.setFont(&TomThumb);
  oled.setCursor(0, rfcpower::FOOTER_TOP_Y + (compact ? 5 : 0));
  while (*status && oled.getCursorX() + (compact ? 4 : 6) <= oled.width() - rfcpower::TX_WIDTH - 2)
    oled.write(static_cast<uint8_t>(*status++));
  rfcpower::drawTxPower(oled);
}

// Zeichnet den kompletten OLED-Inhalt mit festen Zeilenpositionen neu.
inline void drawMessageScreen(const char* title, const char* text, const char* footer) {
  if (!oledReady) return;
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextWrap(false);
  oled.setCursor(0, 0);
  for (const char* c = title; *c && oled.getCursorX() + 6 <= rfcpower::X; ++c) {
    oled.write((uint8_t)*c);
  }
  rfcpower::draw(oled);
  oled.drawFastHLine(0, 11, 128, SSD1306_WHITE);
  for (size_t i = 0; text[i] && i < rfc::MAX_TEXT; ++i) {
    oled.setCursor((i % 21) * 6, 13 + (i / 21) * 8);
    oled.write((uint8_t)text[i]);
  }
  drawBridgeFooter(footer);
  oled.display();
}

inline void displayText(const char* title, const char* text, const char* footer) {
  if (!oledReady) return;
  using namespace rfcdisplay;
  snprintf(messageTitle, sizeof(messageTitle), "%s", title);
  snprintf(messageText, sizeof(messageText), "%s", text);
  snprintf(messageFooter, sizeof(messageFooter), "%s", footer);
  messagePending = true;
  if (screen == Screen::Messages) drawMessageScreen(title, text, footer);
}

inline void drawPiServiceRow(const char* label, bool active, int y) {
  oled.setCursor(0, y);
  oled.print(label);
  oled.setCursor(104, y);
  oled.print(rfc::piServiceText(active));
}

inline void showPiStatus() {
  oled.clearDisplay();
  oled.setFont(nullptr);
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextWrap(false);

  oled.setCursor(25, 0);
  oled.print("RFC Bridge V4");
  rfcpower::draw(oled);
  oled.drawFastHLine(0, 10, 128, SSD1306_WHITE);
  drawPiServiceRow("Node-RED", rfc::piServices.nodeRed, 15);
  drawPiServiceRow("MQTT", rfc::piServices.mqtt, 26);
  drawPiServiceRow("MariaDB", rfc::piServices.database, 37);
  char footer[16];
  snprintf(footer, sizeof(footer), "Pi: %s", rfc::piStatusText());
  drawBridgeFooter(footer);
  oled.display();
}

inline void pollPiStatus() {
  if (!oledReady) return;
  using namespace rfcdisplay;
  const uint32_t now = millis();
  if (screen == Screen::Splash && now - screenStarted < SPLASH_MS) return;

  rfcpower::poll(oled);

  if (!rfc::piReady()) {
    // Solange der Pi erreichbar ist, bilden die unteren drei Bits seine Dienste ab.
    const uint8_t piState = rfc::piReachable()
      ? 8 + 4 * rfc::piServices.nodeRed + 2 * rfc::piServices.mqtt
          + rfc::piServices.database
      : rfc::piServices.received;
    if (screen != Screen::PiStatus || lastPiState != piState) {
      screen = Screen::PiStatus;
      lastPiState = piState;
      showPiStatus();
    }
    return;
  }

  if (screen == Screen::Messages) return;
  if (screen != Screen::PiOnline) {
    screen = Screen::PiOnline;
    showPiStatus();
    screenStarted = millis();
    return;
  }
  if (now - screenStarted < ONLINE_HOLD_MS) return;

  screen = Screen::Messages;
  if (messagePending) {
    drawMessageScreen(messageTitle, messageText, messageFooter);
  } else {
    drawMessageScreen("RFC Bridge V4", "Bereit fuer Uebertragung", "Pi: ONLINE");
  }
}
