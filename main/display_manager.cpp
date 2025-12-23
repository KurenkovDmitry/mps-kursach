#include "display_manager.h"

#include <Wire.h>

DisplayManager::DisplayManager()
    : displays_{Adafruit_SSD1306(kScreenWidth, kScreenHeight, &Wire, -1),
                Adafruit_SSD1306(kScreenWidth, kScreenHeight, &Wire, -1),
                Adafruit_SSD1306(kScreenWidth, kScreenHeight, &Wire, -1)},
      mux_(nullptr),
      powered_(false) {}

// Initialize OLED panels behind the TCA9548A and apply basic defaults.
bool DisplayManager::begin(TcaMultiplexer* multiplexer) {
  mux_ = multiplexer;
  bool ok = true;
  for (uint8_t i = 0; i < kTotalDisplays; ++i) {
    mux_->selectChannel(i);
    if (!displays_[i].begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
      ok = false;
      continue;
    }
    displays_[i].setTextSize(1);
    displays_[i].setTextColor(SSD1306_WHITE);
    displays_[i].cp437(true);
    displays_[i].clearDisplay();
    displays_[i].display();
  }
  powered_ = true;
  return ok;
}

void DisplayManager::clearAll() {
  for (uint8_t i = 0; i < kTotalDisplays; ++i) {
    mux_->selectChannel(i);
    displays_[i].clearDisplay();
  }
}

void DisplayManager::clearTop() {
  for (uint8_t i = 0; i < kTopDisplayCount; ++i) {
    mux_->selectChannel(i);
    displays_[i].clearDisplay();
  }
}

void DisplayManager::clearBottom() {
  mux_->selectChannel(2);
  displays_[2].clearDisplay();
}

void DisplayManager::flush() {
  for (uint8_t i = 0; i < kTotalDisplays; ++i) {
    mux_->selectChannel(i);
    displays_[i].display();
  }
}

void DisplayManager::setPower(bool on) {
  if (powered_ == on) {
    return;
  }
  powered_ = on;
  for (uint8_t i = 0; i < kTotalDisplays; ++i) {
    mux_->selectChannel(i);
    displays_[i].ssd1306_command(on ? SSD1306_DISPLAYON : SSD1306_DISPLAYOFF);
  }
}

void DisplayManager::printTopText(const String& text, int16_t x, int16_t y) {
  int16_t cursorX = x;
  int16_t cursorY = y;
  for (uint16_t i = 0; i < text.length(); ++i) {
    char c = text.charAt(i);
    if (c == '\n') {
      cursorY += 8;
      cursorX = x;
      continue;
    }
    if (cursorX < 0) {
      cursorX += 6;
      continue;
    }
    if (cursorX >= kScreenWidth * kTopDisplayCount) {
      continue;
    }

    uint8_t channel = cursorX / kScreenWidth;
    int16_t localX = cursorX - channel * kScreenWidth;
    mux_->selectChannel(channel);
    displays_[channel].setCursor(localX, cursorY);
    displays_[channel].write(c);
    cursorX += 6;
  }
}

void DisplayManager::printBottomText(const String& text, int16_t x, int16_t y) {
  mux_->selectChannel(2);
  displays_[2].setCursor(x, y);
  displays_[2].print(text);
}

void DisplayManager::drawTopHorizontalLine(int16_t x, int16_t y, int16_t length) {
  if (y < 0 || y >= kScreenHeight) {
    return;
  }
  int16_t endX = x + length;
  if (endX <= 0 || x >= kScreenWidth * kTopDisplayCount) {
    return;
  }
  if (x < 0) x = 0;
  if (endX > kScreenWidth * kTopDisplayCount) endX = kScreenWidth * kTopDisplayCount;

  for (uint8_t channel = 0; channel < kTopDisplayCount; ++channel) {
    int16_t offset = channel * kScreenWidth;
    int16_t localStart = x - offset;
    int16_t localEnd = endX - offset;
    if (localEnd <= 0 || localStart >= kScreenWidth) {
      continue;
    }
    if (localStart < 0) localStart = 0;
    if (localEnd > kScreenWidth) localEnd = kScreenWidth;
    int16_t segmentLength = localEnd - localStart;
    if (segmentLength <= 0) {
      continue;
    }
    mux_->selectChannel(channel);
    displays_[channel].drawFastHLine(localStart, y, segmentLength, SSD1306_WHITE);
  }
}

void DisplayManager::drawTopVerticalLine(int16_t x, int16_t y, int16_t length) {
  if (x < 0 || x >= kScreenWidth * kTopDisplayCount) {
    return;
  }
  if (y >= kScreenHeight) {
    return;
  }
  if (y < 0) {
    length += y;
    y = 0;
  }
  if (length <= 0) {
    return;
  }
  if (y + length > kScreenHeight) {
    length = kScreenHeight - y;
  }
  uint8_t channel = x / kScreenWidth;
  int16_t localX = x - channel * kScreenWidth;
  mux_->selectChannel(channel);
  displays_[channel].drawFastVLine(localX, y, length, SSD1306_WHITE);
}

void DisplayManager::drawTopRect(int16_t x, int16_t y, int16_t w, int16_t h) {
  drawTopHorizontalLine(x, y, w);
  drawTopHorizontalLine(x, y + h - 1, w);
  drawTopVerticalLine(x, y, h);
  drawTopVerticalLine(x + w - 1, y, h);
}

void DisplayManager::fillTopRect(int16_t x, int16_t y, int16_t w, int16_t h) {
  if (w <= 0 || h <= 0) {
    return;
  }
  int16_t endX = x + w;
  if (endX <= 0 || x >= kScreenWidth * kTopDisplayCount) {
    return;
  }
  if (x < 0) x = 0;
  if (endX > kScreenWidth * kTopDisplayCount) endX = kScreenWidth * kTopDisplayCount;
  if (y < 0) {
    h += y;
    y = 0;
  }
  if (y + h > kScreenHeight) {
    h = kScreenHeight - y;
  }
  for (uint8_t channel = 0; channel < kTopDisplayCount; ++channel) {
    int16_t offset = channel * kScreenWidth;
    int16_t localStart = x - offset;
    int16_t localEnd = endX - offset;
    if (localEnd <= 0 || localStart >= kScreenWidth) {
      continue;
    }
    if (localStart < 0) localStart = 0;
    if (localEnd > kScreenWidth) localEnd = kScreenWidth;
    int16_t localWidth = localEnd - localStart;
    if (localWidth <= 0) {
      continue;
    }
    mux_->selectChannel(channel);
    displays_[channel].fillRect(localStart, y, localWidth, h, SSD1306_WHITE);
  }
}

void DisplayManager::fillBottomRect(int16_t x, int16_t y, int16_t w, int16_t h) {
  if (w <= 0 || h <= 0) {
    return;
  }
  if (x >= kScreenWidth || y >= kScreenHeight) {
    return;
  }
  if (x < 0) {
    w += x;
    x = 0;
  }
  if (y < 0) {
    h += y;
    y = 0;
  }
  if (x + w > kScreenWidth) {
    w = kScreenWidth - x;
  }
  if (y + h > kScreenHeight) {
    h = kScreenHeight - y;
  }
  if (w <= 0 || h <= 0) {
    return;
  }
  mux_->selectChannel(2);
  displays_[2].fillRect(x, y, w, h, SSD1306_WHITE);
}

Adafruit_SSD1306& DisplayManager::topDisplay(uint8_t index) {
  return displays_[index % kTopDisplayCount];
}

Adafruit_SSD1306& DisplayManager::bottomDisplay() {
  return displays_[2];
}
