// RFCHardware.h
// Einmalige Hardwareinitialisierung in setup(): USB, GPIOs, OLED und LoRa.
// Die kurzen Startverzögerungen gehören nur zur Initialisierung, nicht zum normalen Polling.

#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"
#if !ARDUINO_USB_CDC_ON_BOOT
#error "V4: USB CDC On Boot muss Enabled sein"
#endif

// Initialisiert die Board-Hardware einmalig; meldet anschließend bereit oder einen konkreten Fehler.
inline void beginHardware() {
  Serial.begin(115200);
  pinMode(PRG_PIN,INPUT_PULLUP);
  sessionId = esp_random();
  if (!sessionId) sessionId = 1;
  pinMode(36, OUTPUT);
  digitalWrite(36, LOW);
  delay(100);
  Wire.begin(17, 18);
  const bool allocated = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C, true, false);
  Wire.beginTransmission(0x3C);
  oledReady = (Wire.endTransmission() == 0) && allocated;
  loadTransmitPower();
  displayText("RFC V4 Bridge", "Starte LoRa...", "868.1 MHz / SF7");
  // V4.2 GC1109: power and chip enable. CPS=LOW -> TX bypass,
  // no external PA boost. CTX is driven by SX1262 DIO2 automatically.
  pinMode(7, OUTPUT);
  digitalWrite(7, HIGH);
  pinMode(2, OUTPUT);
  digitalWrite(2, HIGH);
  pinMode(46, OUTPUT);
  digitalWrite(46, LOW);
  delay(20);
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
  if (radioReady) {
    radio.setDio1Action(onRadioInterrupt);
    beginReceive();
  }
  if (radioReady) {
    displayText("RFC V4 Bridge",
    "USB bereit. PRG 3s halten fuer Suchmodus.",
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
