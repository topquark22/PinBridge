#include "PinBridge.h"
#include "detail/CborMap.h"
#include "detail/ArduinoSerialTransport.h"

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
constexpr uint16_t MethodGroup = 66;
constexpr uint16_t BadResource = 1;
constexpr uint16_t BadMethod = 1;
constexpr uint16_t NoSession = 1;
constexpr uint8_t UpdateBudget = 64;
const char Version[] = "1.2.1"; // Library release; independent of service versions.

const char* architecture() {
#if defined(ARDUINO_ARCH_AVR) || defined(__AVR__) || defined(ARDUINO_AVR_NANO)
  return "AVR";
#elif defined(ARDUINO_ARCH_SAMD)
  return "SAMD";
#elif defined(ARDUINO_ARCH_ESP8266)
  return "ESP8266";
#elif defined(ARDUINO_ARCH_ESP32)
  return "ESP32";
#elif defined(ARDUINO_ARCH_SILABS)
  return "SILABS";
#else
  return "unknown";
#endif
}

#ifndef PINBRIDGE_NO_DEFAULT_TRANSPORT
ArduinoSerialTransport& defaultTransport() {
  static ArduinoSerialTransport transport;
  return transport;
}
#endif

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

// Preserve a numeric argument's out-of-range status for bounded validation
// without truncating the wire's 64-bit value to a valid small value.
bool boundedValue(const CborMap& map, const char* key, uint16_t& result) {
  uint64_t value;
  if (!map.getUInt(key, value)) return false;
  result = value > UINT16_MAX ? UINT16_MAX : uint16_t(value);
  return true;
}

ServiceStatus gpioStatus(ResourceStatus status) {
  if (status == ResourceStatus::Ok) return ServiceStatus::ok();
  const uint8_t code = uint8_t(status);
  return ServiceStatus::serviceError(code >= 3 && code <= 9
                                     ? code : uint8_t(ResourceStatus::Failed));
}

bool putString(CborWriter& writer, const char* key, const char* value) {
  return writer.putText(key, value, strlen(value));
}

} // namespace

#ifndef PINBRIDGE_NO_DEFAULT_TRANSPORT
PinBridge::PinBridge() : PinBridge(defaultTransport()) {}
#endif

PinBridge::PinBridge(PinBridgeTransport& transport)
    : transport_(transport), dispatcher_(registry_), receiver_(rx_, sizeof(rx_)),
      appName_("PinBridge"), appVersion_(Version), active_(false), updating_(false) {}

bool PinBridge::begin(unsigned long baud) {
  if (active_ || baud != 115200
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

bool PinBridge::registerResource(const ResourceDescriptor& descriptor, void* context) {
  return !active_ && resources_.add(descriptor, context);
}

bool PinBridge::registerMethod(const MethodDescriptor& descriptor,
                               ServiceHandler handler, void* context) {
  return !active_ && methods_.add(descriptor, handler, context);
}

bool PinBridge::registerService(const ServiceDescriptor& descriptor,
                                ServiceHandler handler, void* context) {
  return !active_ && registry_.add(descriptor, handler, context);
}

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
  const CommandRoute route = dispatcher_.route(header, resources_.count() != 0, methods_.count() != 0);
  if (route.kind == RouteKind::Unsupported) {
    error(header, 0, NotSupported, false);
    return;
  }

  CborMap request;
  if (!request.parse(rx_ + SmpHeaderSize, header.length)) {
    error(header, 0, Invalid, false);
    return;
  }
  const bool stateful = route.kind == RouteKind::Gpio || route.kind == RouteKind::Method
      || route.kind == RouteKind::Application;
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
    case RouteKind::Method:
      status = methodCommand(header, request, reply);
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
  if ((route.kind == RouteKind::Application || route.kind == RouteKind::Method)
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
    const bool gpioEnabled = resources_.count() != 0;
    const bool methodsEnabled = methods_.count() != 0;
    if (header.command == 2) {
      uint16_t index = 0, group;
      if (request.count() && (request.count() != 1 || !uint16(request, "index", index))) {
        return ServiceStatus::managementError(Invalid);
      }
      if (!dispatcher_.groupAt(index, gpioEnabled, methodsEnabled, group)) {
        return ServiceStatus::managementError(NotFound);
      }
      reply.putUInt("group", group);
      if (index + 1 == dispatcher_.groupCount(gpioEnabled, methodsEnabled)) reply.putBool("end", true);
    } else {
      if (request.count()) return ServiceStatus::managementError(Invalid);
      const uint8_t count = dispatcher_.groupCount(gpioEnabled, methodsEnabled);
      if (header.command == 0) reply.putUInt("count", count);
      else {
        uint16_t groups[ServiceRegistry::Capacity + 5];
        for (uint8_t i = 0; i < count; ++i) dispatcher_.groupAt(i, gpioEnabled, methodsEnabled, groups[i]);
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
      putString(reply, "arch", architecture());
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
      if (group == GpioGroup && resources_.count()) {
        name = "org.pinbridge.gpio";
        major = 2;
      } else if (group == MetadataGroup) {
        name = "org.pinbridge.metadata";
        major = 2;
      } else if (group == MethodGroup && methods_.count()) {
        name = "org.pinbridge.methods";
      } else {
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
  uint16_t index, value = 0;
  if (command == 0) {
    if (request.count() != 1) return ServiceStatus::managementError(Invalid);
    reply.putUInt("count", resources_.count());
    return ServiceStatus::ok();
  }
  if (command == 1) {
    if (request.count() != 2 || !boundedValue(request, "index", index)) {
      return ServiceStatus::managementError(Invalid);
    }
    const ResourceEntry* entry = resources_.at(index);
    if (!entry) return ServiceStatus::serviceError(BadResource);
    putString(reply, "name", entry->descriptor->name);
    reply.putUInt("caps", ResourceRegistry::capabilities(*entry->descriptor));
    return ServiceStatus::ok();
  }

  const char* name;
  size_t length;
  if (!request.getText("name", name, length) || !validName(name, length)) {
    return ServiceStatus::managementError(Invalid);
  }
  // Validate the complete command shape and argument types before dispatch.
  uint16_t mode = 0;
  const bool hasValue = request.has("value");
  switch (command) {
    case 2:
      if (request.count() != (hasValue ? 4 : 3) || !boundedValue(request, "mode", mode)
          || (hasValue && !boundedValue(request, "value", value))) {
        return ServiceStatus::managementError(Invalid);
      }
      break;
    case 4:
      if (request.count() != 3 || !boundedValue(request, "value", value)) {
        return ServiceStatus::managementError(Invalid);
      }
      break;
    case 6:
      if (request.count() != 3 || !boundedValue(request, "duty", value)) {
        return ServiceStatus::managementError(Invalid);
      }
      break;
    case 3:
    case 5:
    case 7:
      if (request.count() != 2) return ServiceStatus::managementError(Invalid);
      break;
    default:
      return ServiceStatus::managementError(NotSupported);
  }

  const ResourceEntry* entry = resources_.find(name, length);
  if (!entry) return ServiceStatus::serviceError(BadResource);
  const ResourceDescriptor& descriptor = *entry->descriptor;
  void* const context = entry->context;

  // Every success response fits in the fixed packet buffer: the common sid
  // was already encoded, and only READ/ANALOG add a bounded integer.
  switch (command) {
    case 2:
      if (mode > 2) return gpioStatus(ResourceStatus::BadMode);
      if (hasValue && (mode != 2 || value > 1)) return gpioStatus(ResourceStatus::BadValue);
      if (!descriptor.configure || !(descriptor.modes & (1u << mode))) {
        return gpioStatus(ResourceStatus::Unsupported);
      }
      return gpioStatus(descriptor.configure(context, ResourceMode(mode), value != 0));
    case 3: {
      if (!descriptor.read) return gpioStatus(ResourceStatus::Unsupported);
      bool digital = false;
      const ResourceStatus status = descriptor.read(context, digital);
      if (status == ResourceStatus::Ok) reply.putUInt("value", digital ? 1 : 0);
      return gpioStatus(status);
    }
    case 4:
      if (value > 1) return gpioStatus(ResourceStatus::BadValue);
      if (!descriptor.write) return gpioStatus(ResourceStatus::Unsupported);
      return gpioStatus(descriptor.write(context, value != 0));
    case 5: {
      if (!descriptor.analog) return gpioStatus(ResourceStatus::Unsupported);
      // An unassigned analogue result also fails the normalized range check.
      value = UINT16_MAX;
      const ResourceStatus status = descriptor.analog(context, value);
      if (status == ResourceStatus::Ok) {
        if (value > 1023) return gpioStatus(ResourceStatus::Failed);
        reply.putUInt("value", value);
      }
      return gpioStatus(status);
    }
    case 6:
      if (value > 255) return gpioStatus(ResourceStatus::BadValue);
      if (!descriptor.pwm) return gpioStatus(ResourceStatus::Unsupported);
      return gpioStatus(descriptor.pwm(context, uint8_t(value)));
    case 7:
      if (!descriptor.release) return gpioStatus(ResourceStatus::Unsupported);
      return gpioStatus(descriptor.release(context));
    default:
      return ServiceStatus::managementError(NotSupported);
  }
}

ServiceStatus PinBridge::methodCommand(const SmpHeader& header, const CborMap& request,
                                       CborWriter& reply) {
  if (header.command == 0) {
    if (request.count() != 1) return ServiceStatus::managementError(Invalid);
    reply.putUInt("count", methods_.count());
    return ServiceStatus::ok();
  }
  if (header.command == 1) {
    uint16_t index;
    if (request.count() != 2 || !boundedValue(request, "index", index)) {
      return ServiceStatus::managementError(Invalid);
    }
    const MethodEntry* entry = methods_.at(index);
    if (!entry) return ServiceStatus::serviceError(BadMethod);
    putString(reply, "name", entry->descriptor->name);
    reply.putUInt("ops", entry->descriptor->operations);
    return ServiceStatus::ok();
  }
  const char* name;
  size_t length;
  if (header.command != 2) return ServiceStatus::managementError(NotSupported);
  if (!request.getText("method", name, length) || !validName(name, length)) {
    return ServiceStatus::managementError(Invalid);
  }
  const MethodEntry* entry = methods_.find(name, length);
  if (!entry) return ServiceStatus::serviceError(BadMethod);
  const uint8_t operation = header.operation == 0 ? ServiceRead : ServiceWrite;
  if (entry->descriptor->operations != operation) return ServiceStatus::managementError(NotSupported);
  ServiceRequest view(&request, header.operation, header.command, true);
  ServiceReply builder(&reply, true);
  const ServiceStatus status = entry->handler(view, builder, entry->context);
  // Method handlers cannot emit group 66's reserved error codes.
  if (status.groupSpecific && status.code < 256) return ServiceStatus::managementError(Invalid);
  return status;
}
