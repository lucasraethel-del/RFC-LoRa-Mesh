// RFCSerial.h
// Liest zeilenweise USB-Kommandos und prüft sie vor der Ausführung.
// Eine Zeile endet mit Newline; ungültige oder überlange Eingaben werden verworfen.

#pragma once
#include "RFCServices.h"
#include "RFCDisplay.h"

// Verarbeitet eine vollständige, nullterminierte Befehlszeile.
inline void command(const char* line) {
  if (!strcmp(line, "EXAMPLE")) {
    event("example_ready");
    return;
  }
  if (!strcmp(line, "PING")) {
    event("pong");
    return;
  }
  if (!strcmp(line, "STATUS") || !strcmp(line, "INFO")) {
    status("status");
    return;
  }
  event("unknown_command");
}

// Liest pro Aufruf höchstens 256 Zeichen, damit andere Aufgaben in loop() ebenfalls Zeit erhalten.
inline void pollSerial() {
  for (int i = 0; i < 256 && Serial.available(); ++i) {
    const char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (inputInvalid) event("invalid_serial_line");
      else if (inputLength) {
        inputLine[inputLength] = 0;
        command(inputLine);
      }
      inputLength = 0;
      inputInvalid = false;
    } else if (!inputInvalid) {
      if (c && inputLength < sizeof(inputLine) - 1) inputLine[inputLength++] = c;
      else inputInvalid = true;
    }
  }
}
