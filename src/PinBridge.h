#pragma once

#include <Arduino.h>
#include "PinBridgeServices.h"
#include "PinBridgeTransport.h"
#include "PinBridgeResources.h"
#include "detail/NamedRegistry.h"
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
#ifndef PINBRIDGE_NO_DEFAULT_TRANSPORT
  PinBridge();
#endif
  explicit PinBridge(PinBridgeTransport& transport);

  bool begin(unsigned long baud = 115200);
  void update();
  void end();

  bool setApplicationInfo(const char* name, const char* version);
  bool registerResource(const ResourceDescriptor& descriptor, void* context = nullptr);
  bool registerMethod(const MethodDescriptor& descriptor,
                      ServiceHandler handler, void* context = nullptr);
  bool registerService(const ServiceDescriptor& descriptor,
                       ServiceHandler handler, void* context = nullptr);

  PinBridge(const PinBridge&) = delete;
  PinBridge& operator=(const PinBridge&) = delete;

private:
  PinBridgeTransport& transport_;
  pinbridge::detail::ResourceRegistry resources_;
  pinbridge::detail::MethodRegistry methods_;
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
  ServiceStatus methodCommand(const pinbridge::detail::SmpHeader& header,
                              const pinbridge::detail::CborMap& request,
                              pinbridge::detail::CborWriter& reply);
};
