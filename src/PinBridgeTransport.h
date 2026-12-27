#pragma once

#include <stdint.h>

// Ordered byte transport. All I/O methods must return without waiting.
class PinBridgeTransport {
public:
  virtual ~PinBridgeTransport() {}
  virtual bool begin(unsigned long baud) = 0;
  virtual void end() = 0;
  virtual int readByte() = 0; // -1 if no byte is available.
  virtual bool writeByte(uint8_t byte) = 0; // false: no byte consumed.
  virtual bool reservesPin(uint8_t pin) const {
    (void)pin;
    return false;
  }
};
