#ifndef BUTTONS_H
#define BUTTONS_H

#include "config.h"

enum class ButtonId {
  Up,
  Down,
  Left,
  Right,
  Ok,
  Back,
  Func1,
  Func2,
  Func3,
  Power,
};

class ButtonManager {
 public:
  ButtonManager();

  void begin();
  void update();

  bool wasPressed(ButtonId id);
  bool isHeld(ButtonId id) const;

 private:
  struct ButtonState {
    uint8_t pin;
    bool lastStable;
    bool lastReading;
    unsigned long lastChangeMs;
    bool pressedEvent;
  };

  ButtonState buttons_[10];
};

#endif  // BUTTONS_H
