#ifndef TCA_MULTIPLEXER_H
#define TCA_MULTIPLEXER_H

#include <Arduino.h>
#include <Wire.h>

class TcaMultiplexer {
 public:
  explicit TcaMultiplexer(uint8_t address);

  void begin();
  void selectChannel(uint8_t channel);

 private:
  uint8_t address_;
  int8_t current_channel_;
};

#endif  // TCA_MULTIPLEXER_H
