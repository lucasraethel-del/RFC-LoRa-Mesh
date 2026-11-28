#pragma once
#include <stdint.h>

// Entprellter PRG-Taster: kurzer Druck erst beim Loslassen, langer Druck einmalig
// nach drei Sekunden. Ein beim Einschalten gehaltener Taster muss erst losgelassen
// werden. update() behält den bisherigen Rückgabewert für den langen Druck bei.
class RFCButton {
  bool raw_ = false, stable_ = false, armed_ = false, fired_ = false;
  bool shortPending_ = false;
  uint32_t changed_ = 0, pressedAt_ = 0;
  public:
  bool update(bool pressed, uint32_t now) {
    if (pressed != raw_) {
      raw_ = pressed;
      changed_ = now;
    }
    if (now - changed_ < 40) return false;

    if (stable_ != raw_) {
      stable_ = raw_;
      if (stable_) {
        pressedAt_ = now;
        fired_ = false;
      } else {
        // Ein langer Druck darf beim Loslassen keine Nachricht bestätigen.
        if (armed_ && !fired_ && now - pressedAt_ < 3000) shortPending_ = true;
        armed_ = true;
        fired_ = false;
      }
    }
    if (!stable_) armed_ = true;
    if (stable_ && armed_ && !fired_ && now - pressedAt_ >= 3000) {
      fired_ = true;
      return true;
    }
    return false;
  }

  // Ein Ereignis wird genau einmal abgeholt, damit loop() es nicht wiederholt ausführt.
  bool takeShortPress() {
    const bool pressed = shortPending_;
    shortPending_ = false;
    return pressed;
  }
};
