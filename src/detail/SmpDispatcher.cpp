#include "SmpDispatcher.h"

#include <string.h>

namespace pinbridge {
namespace detail {

CommandRoute SmpDispatcher::route(const SmpHeader& header, bool gpioEnabled, bool methodsEnabled) const {
  if (header.version != 1 || (header.operation != 0 && header.operation != 2)) {
    return {RouteKind::Unsupported, nullptr};
  }
  const bool read = header.operation == 0;
  const uint8_t command = header.command;
  switch (header.group) {
    case 0:
      if (command == 0 || (read && command == 6)) return {RouteKind::Os, nullptr};
      break;
    case 10:
      if (read && command <= 2) return {RouteKind::Enumeration, nullptr};
      break;
    case 64:
      if (gpioEnabled) {
        if ((read && (command == 0 || command == 1 || command == 3 || command == 5))
            || (!read && (command == 2 || command == 4 || command == 6
                          || command == 7))) {
          return {RouteKind::Gpio, nullptr};
        }
      }
      break;
    case 65:
      if ((read && command <= 2) || (!read && command == 3)) {
        return {RouteKind::Metadata, nullptr};
      }
      break;
    case 66:
      if (methodsEnabled && ((read && command <= 1) || command == 2)) {
        return {RouteKind::Method, nullptr};
      }
      break;
    default: {
      const ServiceEntry* service = registry_.find(header.group);
      if (service && registry_.supports(*service->descriptor, command, header.operation)) {
        return {RouteKind::Application, service};
      }
      break;
    }
  }
  return {RouteKind::Unsupported, nullptr};
}

uint8_t SmpDispatcher::groupCount(bool gpioEnabled, bool methodsEnabled) const {
  return registry_.count() + 3 + (gpioEnabled ? 1 : 0) + (methodsEnabled ? 1 : 0);
}

bool SmpDispatcher::groupAt(uint16_t index, bool gpioEnabled, bool methodsEnabled,
                            uint16_t& group) const {
  if (index >= groupCount(gpioEnabled, methodsEnabled)) return false;
  if (index == 0) group = 0;
  else if (index == 1) group = 10;
  else {
    index -= 2;
    if (gpioEnabled) {
      if (index == 0) {
        group = 64;
        return true;
      }
      --index;
    }
    if (index == 0) group = 65;
    else if (methodsEnabled && index == 1) group = 66;
    else group = registry_.at(uint8_t(index - (methodsEnabled ? 2 : 1)))->descriptor->group;
  }
  return true;
}

void SmpSession::clear() {
  memset(token_, 0, sizeof(token_));
  active_ = false;
}

bool SmpSession::establish(const uint8_t* token, size_t size) {
  if (!token || size != TokenSize) return false;
  memcpy(token_, token, TokenSize);
  active_ = true;
  return true;
}

bool SmpSession::matches(const uint8_t* token, size_t size) const {
  return active_ && token && size == TokenSize && memcmp(token_, token, TokenSize) == 0;
}

} // namespace detail
} // namespace pinbridge
