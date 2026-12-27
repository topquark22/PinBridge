#pragma once

#include <Arduino.h>
#include "PinBridgeServices.h"
#include "PinBridgeTransport.h"
#include "detail/GpioController.h"
#include "detail/SmpDispatcher.h"
#include "detail/SmpSerial.h"

namespace pinbridge {
namespace detail {
class CborMap;
class CborWriter;
}
}

class PinBridge {
public:
  PinBridge();
  explicit PinBridge(PinBridgeTransport& transport);

  bool begin(unsigned long baud = 115200);
  void update();
  void end();

  bool setApplicationInfo(const char* name, const char* version);
  bool enableGPIO(bool enabled);
  bool registerService(const ServiceDescriptor& descriptor,
                       ServiceHandler handler, void* context = nullptr);

  bool reservePin(uint8_t pin);
  bool unreservePin(uint8_t pin);
  bool isReserved(uint8_t pin) const;
  bool isClaimed(uint8_t pin) const;
  bool releasePin(uint8_t pin);
  void releaseAll();

  PinBridge(const PinBridge&) = delete;
  PinBridge& operator=(const PinBridge&) = delete;

private:
  PinBridgeTransport& transport_;
  pinbridge::detail::GpioBackend& backend_;
  pinbridge::detail::GpioController gpio_;
  pinbridge::detail::ServiceRegistry registry_;
  pinbridge::detail::SmpDispatcher dispatcher_;
  pinbridge::detail::SmpSession session_;
  uint8_t rx_[pinbridge::detail::SmpPacketCapacity];
  uint8_t tx_[pinbridge::detail::SmpPacketCapacity];
  pinbridge::detail::SmpSerialReceiver receiver_;
  pinbridge::detail::SmpSerialTransmitter transmitter_;
  const char* appName_;
  const char* appVersion_;
  bool active_;
  bool gpioEnabled_;
  bool updating_;

  void process(uint16_t size);
  void respond(const pinbridge::detail::SmpHeader& header, size_t size);
  void error(const pinbridge::detail::SmpHeader& header, uint16_t group,
             uint16_t code, bool grouped);
  ServiceStatus standard(const pinbridge::detail::SmpHeader& header,
                         const pinbridge::detail::CborMap& request,
                         pinbridge::detail::CborWriter& reply);
  ServiceStatus metadata(uint8_t command, const pinbridge::detail::CborMap& request,
                         pinbridge::detail::CborWriter& reply);
  ServiceStatus gpioCommand(uint8_t command, const pinbridge::detail::CborMap& request,
                            pinbridge::detail::CborWriter& reply);
};
