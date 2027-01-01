#pragma once

#include "../PinBridgeResources.h"
#include "../PinBridgeServices.h"

// Override consistently for all translation units using build flags.
#ifndef PINBRIDGE_RESOURCE_CAPACITY
#define PINBRIDGE_RESOURCE_CAPACITY 8
#endif
#ifndef PINBRIDGE_METHOD_CAPACITY
#define PINBRIDGE_METHOD_CAPACITY 16
#endif

namespace pinbridge {
namespace detail {

bool validName(const char* name, size_t length);

struct ResourceEntry {
  const ResourceDescriptor* descriptor;
  void* context;
};

class ResourceRegistry {
public:
  static_assert(PINBRIDGE_RESOURCE_CAPACITY >= 1 && PINBRIDGE_RESOURCE_CAPACITY <= 255,
                "PINBRIDGE_RESOURCE_CAPACITY must be in 1..255");
  static constexpr uint8_t Capacity = PINBRIDGE_RESOURCE_CAPACITY;
  ResourceRegistry() : count_(0) {}
  bool add(const ResourceDescriptor& descriptor, void* context);
  uint8_t count() const { return count_; }
  const ResourceEntry* at(uint16_t index) const;
  const ResourceEntry* find(const char* name, size_t length) const;
  static uint8_t capabilities(const ResourceDescriptor& descriptor);

private:
  ResourceEntry entries_[Capacity];
  uint8_t count_;
};

struct MethodEntry {
  const MethodDescriptor* descriptor;
  ServiceHandler handler;
  void* context;
};

class MethodRegistry {
public:
  static_assert(PINBRIDGE_METHOD_CAPACITY >= 1 && PINBRIDGE_METHOD_CAPACITY <= 255,
                "PINBRIDGE_METHOD_CAPACITY must be in 1..255");
  static constexpr uint8_t Capacity = PINBRIDGE_METHOD_CAPACITY;
  MethodRegistry() : count_(0) {}
  bool add(const MethodDescriptor& descriptor, ServiceHandler handler,
           void* context);
  uint8_t count() const { return count_; }
  const MethodEntry* at(uint16_t index) const;
  const MethodEntry* find(const char* name, size_t length) const;

private:
  MethodEntry entries_[Capacity];
  uint8_t count_;
};

} // namespace detail
} // namespace pinbridge
