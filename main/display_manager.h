#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include "config.h"
#include "tca_multiplexer.h"

class DisplayManager {
 public:
  DisplayManager();

  bool begin(TcaMultiplexer* multiplexer);

  void clearAll();
  void clearTop();
  void clearBottom();
  void flush();
  void setPower(bool on);
  bool isPowered() const { return powered_; }

  void printTopText(const String& text, int16_t x, int16_t y);
  void printBottomText(const String& text, int16_t x, int16_t y);

  void drawTopHorizontalLine(int16_t x, int16_t y, int16_t length);
  void drawTopVerticalLine(int16_t x, int16_t y, int16_t length);
  void drawTopRect(int16_t x, int16_t y, int16_t w, int16_t h);
  void fillTopRect(int16_t x, int16_t y, int16_t w, int16_t h);
  void fillBottomRect(int16_t x, int16_t y, int16_t w, int16_t h);

  Adafruit_SSD1306& topDisplay(uint8_t index);  // 0 or 1
  Adafruit_SSD1306& bottomDisplay();

 private:
  Adafruit_SSD1306 displays_[kTotalDisplays];
  TcaMultiplexer* mux_;
  bool powered_;
};

#endif  // DISPLAY_MANAGER_H
