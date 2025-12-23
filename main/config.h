#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// Display configuration
constexpr uint8_t kScreenWidth = 128;
constexpr uint8_t kScreenHeight = 64;
constexpr uint8_t kTopDisplayCount = 2;  // merged into virtual canvas
constexpr uint8_t kTotalDisplays = 3;     // two top, one bottom
constexpr uint8_t kTcaAddress = 0x70;     // TCA9548A I2C address
constexpr uint32_t kI2cFastClock = 400000UL;

// Project configuration
constexpr uint8_t kMaxProjects = 6;
constexpr uint8_t kProjectNameLength = 14;  // leave room for null terminator
constexpr uint8_t kNoteRows = 8;            // notes per column
constexpr uint8_t kNoteColumns = 16;        // beats/bars per project
constexpr uint16_t kDefaultTempoBpm = 90;

// EEPROM layout
constexpr uint16_t kEepromMagic = 0x5A5A;
constexpr uint16_t kEepromMagicAddress = 0;
constexpr uint16_t kEepromHeaderSize = 4;  // magic + count

// Pins (ATmega2560 default digital pins)
constexpr uint8_t kPinBtnUp = 2;
constexpr uint8_t kPinBtnDown = 3;
constexpr uint8_t kPinBtnLeft = 4;
constexpr uint8_t kPinBtnRight = 5;
constexpr uint8_t kPinBtnOk = 6;
constexpr uint8_t kPinBtnBack = 7;
constexpr uint8_t kPinBtnFunc1 = 8;   // context-sensitive (e.g. new project)
constexpr uint8_t kPinBtnFunc2 = 9;   // context-sensitive (e.g. delete)
constexpr uint8_t kPinBtnFunc3 = 10;  // context-sensitive (e.g. rename/play)
constexpr uint8_t kPinBtnPower = 12;  // dedicated power toggle (screen on/off)
constexpr uint8_t kPinBuzzer = 11;

// Timing / debounce
constexpr uint16_t kButtonDebounceMs = 35;
constexpr uint16_t kButtonDebounceFastMs = 15;  // faster stop button response
constexpr uint16_t kUiRepeatDelayMs = 250;

#endif  // CONFIG_H
