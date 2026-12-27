#include "PinBridge.h"
#include "detail/CborMap.h"
#include "detail/NanoBackend.h"

#include <string.h>

using namespace pinbridge::detail;

namespace {

// SMP management error numbers from the public SMP v2 contract.
enum : uint16_t {
  Invalid = 3, NotFound = 5, MessageSize = 7, NotSupported = 8,
  TooOld = 12, TooNew = 13
};

constexpr uint16_t GpioGroup = 64;
constexpr uint16_t MetadataGroup = 65;
constexpr uint16_t NoSession = 1;
constexpr uint8_t UpdateBudget = 64;
const char Version[] = "0.0.2"; // Library release (private service versions remain 1.0).

NanoBackend& defaultBackend() {
  static NanoBackend backend;
  return backend;
}

NanoSerialTransport& defaultTransport() {
  static NanoSerialTransport transport;
  return transport;
}

bool shortText(const char* text) {
  if (!text) return false;
  size_t n = 0;
  while (n < 25 && text[n]) ++n;
  return n && n <= 24 && CborMap::validText(reinterpret_cast<const uint8_t*>(text), n);
}

bool uint16(const CborMap& map, const char* key, uint16_t& result) {
  uint64_t value;
  if (!map.getUInt(key, value) || value > UINT16_MAX) return false;
  result = uint16_t(value);
  return true;
}

// Preserve a numeric argument's out-of-range status for GPIO validation
// without truncating the wire's 64-bit value to a valid small value.
bool gpioValue(const CborMap& map, const char* key, uint16_t& result) {
  uint64_t value;
  if (!map.getUInt(key, value)) return false;
  result = value > UINT16_MAX ? UINT16_MAX : uint16_t(value);
  return true;
}

ServiceStatus gpioStatus(GpioError error) {
  return error == GpioError::Ok ? ServiceStatus::ok()
      : ServiceStatus::serviceError(uint16_t(error));
}

bool putString(CborWriter& writer, const char* key, const char* value) {
  return writer.putText(key, value, strlen(value));
}

} // namespace

PinBridge::PinBridge() : PinBridge(defaultTransport()) {}

PinBridge::PinBridge(PinBridgeTransport& transport)
    : transport_(transport), backend_(defaultBackend()), gpio_(backend_, transport_),
      dispatcher_(registry_), receiver_(rx_, sizeof(rx_)), appName_("PinBridge"),
      appVersion_(Version), active_(false), gpioEnabled_(true), updating_(false) {}

bool PinBridge::begin(unsigned long baud) {
  if (active_ || baud != 115200 || !gpio_.validProfile()
      || !shortText(appName_) || !shortText(appVersion_)) return false;
  if (!transport_.begin(baud)) return false;
  receiver_.reset();
  transmitter_.reset();
  session_.clear();
  active_ = true;
  return true;
}

void PinBridge::end() {
  if (!active_ || updating_) return;
  gpio_.releaseAll();
  receiver_.reset();
  transmitter_.reset();
  session_.clear();
  transport_.end();
  active_ = false;
}

bool PinBridge::setApplicationInfo(const char* name, const char* version) {
  if (active_ || !shortText(name) || !shortText(version)) return false;
  appName_ = name;
  appVersion_ = version;
  return true;
}

bool PinBridge::enableGPIO(bool enabled) {
  if (active_) return false;
  gpioEnabled_ = enabled;
  return true;
}

bool PinBridge::registerService(const ServiceDescriptor& descriptor,
                                ServiceHandler handler, void* context) {
  return !active_ && registry_.add(descriptor, handler, context);
}

bool PinBridge::reservePin(uint8_t pin) { return gpio_.reservePin(pin); }
bool PinBridge::unreservePin(uint8_t pin) { return gpio_.unreservePin(pin); }
bool PinBridge::isReserved(uint8_t pin) const { return gpio_.isReserved(pin); }
bool PinBridge::isClaimed(uint8_t pin) const { return gpio_.isClaimed(pin); }
bool PinBridge::releasePin(uint8_t pin) { return gpio_.releasePin(pin); }
void PinBridge::releaseAll() { gpio_.releaseAll(); }

void PinBridge::update() {
  if (!active_ || updating_) return;
  updating_ = true;
  const uint32_t now = uint32_t(millis());
  receiver_.expire(now);
  transmitter_.pump(transport_, UpdateBudget);
  if (!transmitter_.busy()) {
    for (uint8_t i = 0; i < UpdateBudget; ++i) {
      const int byte = transport_.readByte();
      if (byte < 0) break;
      if (receiver_.push(uint8_t(byte), now)) {
        process(receiver_.packetSize());
        break;
      }
    }
  }
  updating_ = false;
}

void PinBridge::respond(const SmpHeader& header, size_t size) {
  if (size && size <= sizeof(tx_) - SmpHeaderSize
      && header.writeResponse(tx_, sizeof(tx_), uint16_t(size))) {
    transmitter_.start(tx_, uint16_t(SmpHeaderSize + size));
  }
}

void PinBridge::error(const SmpHeader& header, uint16_t group, uint16_t code, bool grouped) {
  CborWriter writer(tx_ + SmpHeaderSize, sizeof(tx_) - SmpHeaderSize);
  if (grouped) writer.putError(group, code);
  else writer.putUInt("rc", code);
  respond(header, writer.finish());
}

void PinBridge::process(uint16_t size) {
  SmpHeader header;
  const SmpHeaderResult parsed = SmpHeader::parseRequest(rx_, size, header);
  if (parsed == SmpHeaderResult::Invalid) return;
  if (parsed != SmpHeaderResult::Ok) {
    error(header, 0, parsed == SmpHeaderResult::TooOld ? TooOld : TooNew, false);
    return;
  }
  const CommandRoute route = dispatcher_.route(header, gpioEnabled_);
  if (route.kind == RouteKind::Unsupported) {
    error(header, 0, NotSupported, false);
    return;
  }

  CborMap request;
  if (!request.parse(rx_ + SmpHeaderSize, header.length)) {
    error(header, 0, Invalid, false);
    return;
  }
  const bool stateful = route.kind == RouteKind::Gpio || route.kind == RouteKind::Application;
  const uint8_t* sid = nullptr;
  size_t sidSize = 0;
  if (stateful && (!request.getBytes("sid", sid, sidSize) || !session_.matches(sid, sidSize))) {
    error(header, MetadataGroup, NoSession, true);
    return;
  }
  if (request.has("rc") || request.has("err")) {
    error(header, 0, Invalid, false);
    return;
  }

  CborWriter reply(tx_ + SmpHeaderSize, sizeof(tx_) - SmpHeaderSize);
  if (stateful && !reply.putBytes("sid", sid, sidSize)) {
    error(header, 0, MessageSize, false);
    return;
  }
  ServiceStatus status = ServiceStatus::ok();
  switch (route.kind) {
    case RouteKind::Os:
    case RouteKind::Enumeration:
      status = standard(header, request, reply);
      break;
    case RouteKind::Metadata:
      status = metadata(header.command, request, reply);
      break;
    case RouteKind::Gpio:
      status = gpioCommand(header.command, request, reply);
      break;
    case RouteKind::Application: {
      ServiceRequest view(&request, header.operation, header.command);
      ServiceReply builder(&reply);
      status = route.service->handler(view, builder, route.service->context);
      break;
    }
    default:
      status = ServiceStatus::managementError(NotSupported);
      break;
  }
  if (status.code) {
    error(header, header.group, status.code, status.groupSpecific);
    return;
  }
  if (status.groupSpecific) {
    error(header, 0, Invalid, false);
    return;
  }
  const size_t length = reply.finish();
  if (!length) {
    error(header, 0, reply.tooLarge() ? MessageSize : Invalid, false);
    return;
  }
  // Validate application replies for duplicate keys and the flat-map bounds.
  // The request has ceased to be needed, so reuse its bounded index storage.
  if (route.kind == RouteKind::Application
      && !request.parse(tx_ + SmpHeaderSize, length)) {
    error(header, 0, Invalid, false);
    return;
  }
  respond(header, length);
}

ServiceStatus PinBridge::standard(const SmpHeader& header, const CborMap& request,
                                   CborWriter& reply) {
  if (header.group == 0) {
    if (header.command == 0) {
      const char* echo;
      size_t length;
      if (request.count() != 1 || !request.getText("d", echo, length)) {
        return ServiceStatus::managementError(Invalid);
      }
      reply.putText("r", echo, length);
    } else {
      if (request.count()) return ServiceStatus::managementError(Invalid);
      reply.putUInt("buf_size", SmpPacketCapacity);
      reply.putUInt("buf_count", 1);
    }
  } else {
    if (header.command == 2) {
      uint16_t index = 0, group;
      if (request.count() && (request.count() != 1 || !uint16(request, "index", index))) {
        return ServiceStatus::managementError(Invalid);
      }
      if (!dispatcher_.groupAt(index, gpioEnabled_, group)) {
        return ServiceStatus::managementError(NotFound);
      }
      reply.putUInt("group", group);
      if (index + 1 == dispatcher_.groupCount(gpioEnabled_)) reply.putBool("end", true);
    } else {
      if (request.count()) return ServiceStatus::managementError(Invalid);
      const uint8_t count = dispatcher_.groupCount(gpioEnabled_);
      if (header.command == 0) reply.putUInt("count", count);
      else {
        uint16_t groups[ServiceRegistry::Capacity + 4];
        for (uint8_t i = 0; i < count; ++i) dispatcher_.groupAt(i, gpioEnabled_, groups[i]);
        reply.putGroups(groups, count);
      }
    }
  }
  return ServiceStatus::ok();
}

ServiceStatus PinBridge::metadata(uint8_t command, const CborMap& request, CborWriter& reply) {
  switch (command) {
    case 0:
      if (request.count()) return ServiceStatus::managementError(Invalid);
      putString(reply, "profile", backend_.profile());
      reply.putUInt("rev", backend_.revision());
      putString(reply, "arch", backend_.architecture());
      putString(reply, "lib", Version);
      break;
    case 1:
      if (request.count()) return ServiceStatus::managementError(Invalid);
      putString(reply, "app", appName_);
      putString(reply, "appver", appVersion_);
      break;
    case 2: {
      uint16_t group, major = 1, minor = 0;
      const char* name;
      if (request.count() != 1 || !uint16(request, "group", group)) {
        return ServiceStatus::managementError(Invalid);
      }
      if (group == GpioGroup && gpioEnabled_) name = "org.pinbridge.gpio";
      else if (group == MetadataGroup) name = "org.pinbridge.metadata";
      else {
        const ServiceEntry* entry = registry_.find(group);
        if (!entry) return ServiceStatus::managementError(NotFound);
        name = entry->descriptor->name;
        major = entry->descriptor->major;
        minor = entry->descriptor->minor;
      }
      putString(reply, "name", name);
      reply.putUInt("major", major);
      reply.putUInt("minor", minor);
      break;
    }
    case 3: {
      const uint8_t* token;
      size_t size;
      if (request.count() != 1 || !request.getBytes("sid", token, size)
          || size != SmpSession::TokenSize) return ServiceStatus::managementError(Invalid);
      if (reply.putBytes("sid", token, size)) session_.establish(token, size);
      break;
    }
    default:
      return ServiceStatus::managementError(NotSupported);
  }
  return ServiceStatus::ok();
}

ServiceStatus PinBridge::gpioCommand(uint8_t command, const CborMap& request, CborWriter& reply) {
  uint16_t pin, value = 0;
  if (command == 0 || command == 8) {
    if (request.count() != 1) return ServiceStatus::managementError(Invalid);
    if (command == 0) reply.putUInt("count", gpio_.count());
    else gpio_.releaseAll();
    return ServiceStatus::ok();
  }
  if (command == 1) {
    if (request.count() != 2 || !gpioValue(request, "index", pin)) {
      return ServiceStatus::managementError(Invalid);
    }
    PinDescriptor descriptor;
    bool reserved;
    if (!gpio_.info(pin, descriptor, reserved)) return gpioStatus(GpioError::BadPin);
    reply.putUInt("pin", descriptor.logical);
    putString(reply, "label", descriptor.label);
    reply.putUInt("caps", descriptor.caps);
    reply.putBool("reserved", reserved);
    return ServiceStatus::ok();
  }
  if (!gpioValue(request, "pin", pin)) return ServiceStatus::managementError(Invalid);
  switch (command) {
    case 2: {
      uint16_t mode;
      const bool hasValue = request.has("value");
      if (request.count() != (hasValue ? 4 : 3) || !gpioValue(request, "mode", mode)
          || (hasValue && !gpioValue(request, "value", value))) {
        return ServiceStatus::managementError(Invalid);
      }
      return gpioStatus(gpio_.mode(pin, mode, hasValue, value));
    }
    case 3: {
      if (request.count() != 2) return ServiceStatus::managementError(Invalid);
      uint8_t digital;
      const GpioError result = gpio_.read(pin, digital);
      if (result == GpioError::Ok) reply.putUInt("value", digital);
      return gpioStatus(result);
    }
    case 4:
      if (request.count() != 3 || !gpioValue(request, "value", value)) {
        return ServiceStatus::managementError(Invalid);
      }
      return gpioStatus(gpio_.write(pin, value));
    case 5: {
      if (request.count() != 2) return ServiceStatus::managementError(Invalid);
      const GpioError result = gpio_.analog(pin, value);
      if (result == GpioError::Ok) reply.putUInt("value", value);
      return gpioStatus(result);
    }
    case 6:
      if (request.count() != 3 || !gpioValue(request, "duty", value)) {
        return ServiceStatus::managementError(Invalid);
      }
      return gpioStatus(gpio_.pwm(pin, value));
    case 7:
      if (request.count() != 2) return ServiceStatus::managementError(Invalid);
      return gpioStatus(gpio_.release(pin));
    default:
      return ServiceStatus::managementError(NotSupported);
  }
}
