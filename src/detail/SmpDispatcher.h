#pragma once

#include "ServiceRegistry.h"
#include "SmpHeader.h"

namespace pinbridge {
namespace detail {

enum class RouteKind : uint8_t {
  Unsupported, Os, Enumeration, Metadata, Gpio, Method, Application
};

struct CommandRoute {
  RouteKind kind;
  const ServiceEntry* service; // Non-null only for Application.
};

// Resolve group, command and SMP operation before any payload handler runs.
// CBOR parsing, session checks and handler invocation are a separate layer.
class SmpDispatcher {
public:
  explicit SmpDispatcher(const ServiceRegistry& registry) : registry_(registry) {}
  CommandRoute route(const SmpHeader& header, bool gpioEnabled, bool methodsEnabled) const;
  uint8_t groupCount(bool gpioEnabled, bool methodsEnabled) const;
  bool groupAt(uint16_t index, bool gpioEnabled, bool methodsEnabled, uint16_t& group) const;

private:
  const ServiceRegistry& registry_;
};

// Logical reset/stale-session detection only; not authentication.
class SmpSession {
public:
  static constexpr uint8_t TokenSize = 8;
  SmpSession() { clear(); }
  void clear();
  bool establish(const uint8_t* token, size_t size);
  bool matches(const uint8_t* token, size_t size) const;

private:
  uint8_t token_[TokenSize];
  bool active_;
};

} // namespace detail
} // namespace pinbridge
