#include "tca_multiplexer.h"

#include "config.h"

TcaMultiplexer::TcaMultiplexer(uint8_t address)
    : address_(address), current_channel_(-1) {}

void TcaMultiplexer::begin() {
  Wire.beginTransmission(address_);
  Wire.write(0x00);
  Wire.endTransmission();
  current_channel_ = -1;
}

void TcaMultiplexer::selectChannel(uint8_t channel) {
  if (channel > 7) {
    return;
  }
  if (static_cast<int8_t>(channel) == current_channel_) {
    return;
  }
  Wire.beginTransmission(address_);
  Wire.write(1 << channel);
  Wire.endTransmission();
  current_channel_ = channel;
}
