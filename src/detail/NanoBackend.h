#pragma once

#include "GpioController.h"

namespace pinbridge {
namespace detail {

// Classic ATmega328P Nano only; profile definition is provisional until
// exercised against the real Arduino core and hardware.
class NanoBackend : public GpioBackend {
public:
  const char* profile() const override { return "AVR_NANO"; }
  const char* architecture() const override { return "AVR"; }
  uint16_t revision() const override { return 1; }
  uint8_t count() const override { return 22; }
  bool descriptor(uint8_t index, PinDescriptor& result) const override;
  void configure(uint8_t pin, GpioMode mode, uint8_t initial) override;
  uint8_t read(uint8_t pin) override;
  void write(uint8_t pin, uint8_t value) override;
  uint16_t analog(uint8_t pin) override;
  void pwm(uint8_t pin, uint8_t duty) override;
  void release(uint8_t pin) override;
};

class NanoSerialTransport : public PinBridgeTransport {
public:
  bool begin(unsigned long baud) override;
  void end() override;
  int readByte() override;
  bool writeByte(uint8_t byte) override;
  bool reservesPin(uint8_t pin) const override { return pin == 0 || pin == 1; }
};

} // namespace detail
} // namespace pinbridge
