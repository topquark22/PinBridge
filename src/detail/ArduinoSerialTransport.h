#pragma once

#include "../PinBridgeTransport.h"

namespace pinbridge {
namespace detail {

// The Arduino core's default Serial byte stream; no board GPIO profile.
class ArduinoSerialTransport : public PinBridgeTransport {
public:
  bool begin(unsigned long baud) override;
  void end() override;
  int readByte() override;
  bool writeByte(uint8_t byte) override;
};

} // namespace detail
} // namespace pinbridge
