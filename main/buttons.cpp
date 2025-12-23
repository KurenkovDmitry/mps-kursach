#include "buttons.h"

#include <Arduino.h>

namespace {
uint8_t toIndex(ButtonId id) {
  return static_cast<uint8_t>(id);
}
}  // namespace

ButtonManager::ButtonManager()
    : buttons_{{kPinBtnUp, false, false, 0UL, false},
               {kPinBtnDown, false, false, 0UL, false},
               {kPinBtnLeft, false, false, 0UL, false},
               {kPinBtnRight, false, false, 0UL, false},
               {kPinBtnOk, false, false, 0UL, false},
               {kPinBtnBack, false, false, 0UL, false},
               {kPinBtnFunc1, false, false, 0UL, false},
               {kPinBtnFunc2, false, false, 0UL, false},
               {kPinBtnFunc3, false, false, 0UL, false},
               {kPinBtnPower, false, false, 0UL, false}} {}

void ButtonManager::begin() {
  for (auto& button : buttons_) {
    pinMode(button.pin, INPUT_PULLUP);
    bool pressed = digitalRead(button.pin) == LOW;
    button.lastStable = pressed;
    button.lastReading = pressed;
    button.lastChangeMs = millis();
    button.pressedEvent = false;
  }
}

void ButtonManager::update() {
  unsigned long now = millis();
  const uint8_t func2Index = toIndex(ButtonId::Func2);
  for (size_t i = 0; i < (sizeof(buttons_) / sizeof(buttons_[0])); ++i) {
    auto& button = buttons_[i];
    uint16_t debounceMs = (i == func2Index) ? kButtonDebounceFastMs : kButtonDebounceMs;
    bool reading = digitalRead(button.pin) == LOW;
    if (reading != button.lastReading) {
      button.lastChangeMs = now;
      button.lastReading = reading;
    }
    if ((now - button.lastChangeMs) >= debounceMs) {
      if (reading != button.lastStable) {
        button.lastStable = reading;
        if (reading) {
          button.pressedEvent = true;
        }
      }
    }
  }
}

bool ButtonManager::wasPressed(ButtonId id) {
  ButtonState& button = buttons_[toIndex(id)];
  if (button.pressedEvent) {
    button.pressedEvent = false;
    return true;
  }
  return false;
}

bool ButtonManager::isHeld(ButtonId id) const {
  return buttons_[toIndex(id)].lastStable;
}
