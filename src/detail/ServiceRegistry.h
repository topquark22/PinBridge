#pragma once

#include "../PinBridgeServices.h"

namespace pinbridge {
namespace detail {

struct ServiceEntry {
  const ServiceDescriptor* descriptor;
  ServiceHandler handler;
  void* context;
};

// Application groups only; built-in groups will be enumerated by the server.
class ServiceRegistry {
public:
  static constexpr uint8_t Capacity = 4;

  ServiceRegistry() : count_(0) {}
  bool add(const ServiceDescriptor& descriptor, ServiceHandler handler,
           void* context);
  uint8_t count() const { return count_; }
  const ServiceEntry* at(uint8_t index) const;
  const ServiceEntry* find(uint16_t group) const;
  static bool supports(const ServiceDescriptor& descriptor, uint8_t command,
                       uint8_t smpOperation);

private:
  ServiceEntry entries_[Capacity];
  uint8_t count_;
  static bool valid(const ServiceDescriptor& descriptor);
};

} // namespace detail
} // namespace pinbridge
