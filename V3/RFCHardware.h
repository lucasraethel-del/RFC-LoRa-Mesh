// RFCHardware.h
// Einmalige Hardwareinitialisierung in setup(): USB, GPIOs, OLED und LoRa.
// Die kurzen Startverzögerungen gehören nur zur Initialisierung, nicht zum normalen Polling.

#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"
#include "rfc_logo_bitmap.h"

// Initialisiert die Board-Hardware einmalig; meldet anschließend bereit oder einen konkreten Fehler.
inline void beginHardware() {
  Serial.begin(115200);
  pinMode(MESSAGE_LED_PIN, OUTPUT);
  analogWrite(MESSAGE_LED_PIN, 0);
  sessionId = esp_random();
  if (!sessionId) sessionId = 1;
  uint64_t mac=ESP.getEfuseMac();
  for(int i=0;i<6;++i) deviceUid[i]=(uint8_t)(mac>>(8*i));
  rfc::uidText(deviceUid,deviceText);
  prefsReady=prefs.begin("rfc-autoid",false);
  pinMode(PRG_PIN,INPUT_PULLUP);
  const uint8_t saved=prefsReady ? prefs.getUChar("node",0) : 0;
  hasStoredId=saved>=3 && saved<=254;
  if (hasStoredId) prefs.getBytes("name", nodeName, sizeof(nodeName));
  nodeName[rfc::MAX_NODE_NAME] = '\0';
  // Known devices revalidate automatically; unknown devices wait for PRG.
  joinAt=millis()+2000+(esp_random()%8000);
  pinMode(36, OUTPUT);
  digitalWrite(36, LOW);
  delay(100);
  Wire.begin(17, 18);
  const bool allocated = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false);
  Wire.beginTransmission(0x3C);
  oledReady = (Wire.endTransmission() == 0) && allocated;
  if (oledReady) {
    oled.clearDisplay();
    oled.drawXBitmap(0, 0, RFC_logo_bits, RFC_logo_width, RFC_logo_height, SSD1306_WHITE);
    oled.display();
  }
  const uint32_t splashStart = millis();
  loadTransmitPower();
  SPI.begin(9, 11, 10, 8);
#if RADIOLIB_VERSION_MAJOR >= 8
  // RadioLib 8 verwendet Hz und konfiguriert den TCXO vor begin().
  ConfigLoRa_t config;
  config.frequency = RF_FREQUENCY_HZ;
  config.bandwidth = RF_BANDWIDTH_HZ;
  config.spreadingFactor = RF_SF;
  config.codingRate = RF_CR;
  config.syncWord = RADIOLIB_LORA_SYNC_WORD_PRIVATE;
  config.power = activeTxDbm;
  config.preambleLength = 8;
  radio.tcxoVoltage = RadioLibTCXOVoltage_t::Voltage1V8;
  radio.useRegulatorLDO = false;
  int state = radio.begin(config);
#else
  int state = radio.begin(RF_FREQUENCY_HZ / 1000000.0f, RF_BANDWIDTH_HZ / 1000.0f,
                          RF_SF, RF_CR, RADIOLIB_SX126X_SYNC_WORD_PRIVATE,
                          activeTxDbm, 8, 1.8, false);
#endif
  if (state == RADIOLIB_ERR_NONE) state = radio.setDio2AsRfSwitch(true);
  if (state == RADIOLIB_ERR_NONE) state = radio.setCRC(2);
  radioReady = state == RADIOLIB_ERR_NONE;
  const uint32_t splashElapsed = millis() - splashStart;
  if (oledReady && splashElapsed < 1500) delay(1500 - splashElapsed);
  if (radioReady) {
    radio.setDio1Action(onRadioInterrupt);
    beginReceive();
  }
  if (radioReady) {
    displayText("RFC V3 Auto-ID",
    hasStoredId ? "Verbinde mit bekannter ID..." : "Erst V4-Suchmodus. Dann hier PRG 3s halten.",
    "868.1 MHz / SF7");
  } else {
    char code[24];
    snprintf(code, sizeof(code), "RadioLib Fehler %d", state);
    displayText("LoRa Startfehler", code, "USB STATUS nutzen");
  }
  const uint32_t start = millis();
  while (!Serial && millis() - start < 1500) delay(10);
  if (!radioReady) event("radio_init_error", 0, state);
  status("ready");
}
