#include "detail/SmpSerial.h"
#include "detail/SmpDispatcher.h"
#include "detail/ArduinoSerialTransport.h"
#include "detail/NamedRegistry.h"
#include <Arduino.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "vectors.h"

using namespace pinbridge::detail;

HardwareSerial Serial;
class Capture : public PinBridgeTransport {
public:
  std::vector<uint8_t> bytes;
  unsigned credit = 0;
  bool begin(unsigned long) override { return true; }
  void end() override {}
  int readByte() override { return -1; }
  bool writeByte(uint8_t byte) override {
    if (!credit) return false;
    --credit;
    bytes.push_back(byte);
    return true;
  }
};

static unsigned feed(SmpSerialReceiver& rx, const uint8_t* bytes, size_t length,
                     uint32_t now = 0) {
  unsigned complete = 0;
  for (size_t i = 0; i < length; ++i) {
    if (rx.push(bytes[i], now)) ++complete;
  }
  return complete;
}

static void testFraming() {
  uint16_t crc = 0;
  for (const char* c = "123456789"; *c; ++c) crc = smpCrcUpdate(crc, *c);
  assert(crc == 0x31c3);
  uint8_t guarded[SmpPacketCapacity + 2];
  guarded[0] = 0xa5;
  guarded[sizeof(guarded) - 1] = 0x5a;
  uint8_t* packet = guarded + 1;
  SmpSerialReceiver rx(packet, SmpPacketCapacity);

  for (const Fixture& f : fixtures) {
    SmpSerialTransmitter tx;
    Capture serial;
    assert(tx.start(f.packet, uint16_t(f.length)));
    assert(!tx.start(f.packet, uint16_t(f.length)));
    while (tx.busy()) {
      serial.credit = 0;
      tx.pump(serial, 64);
      serial.credit = 3;
      tx.pump(serial, 2);
    }
    assert(serial.bytes.size() == f.wireLength);
    assert(memcmp(serial.bytes.data(), f.wire, f.wireLength) == 0);
    assert(feed(rx, f.wire, f.wireLength - 1) == 0);
    assert(rx.push('\n', 0));
    assert(rx.packetSize() == f.length);
    assert(memcmp(packet, f.packet, f.length) == 0);
    assert(feed(rx, f.shortWire, f.shortLength) == 1);
    assert(memcmp(packet, f.packet, f.length) == 0);
    assert(guarded[0] == 0xa5 && guarded[sizeof(guarded) - 1] == 0x5a);
    SmpHeader header;
    assert(SmpHeader::parseRequest(packet, f.length, header) == SmpHeaderResult::Ok);
  }

  const Fixture& f = fixtures[12];
  std::vector<uint8_t> corrupt(f.wire, f.wire + f.wireLength);
  corrupt[10] = corrupt[10] == 'A' ? 'B' : 'A';
  assert(feed(rx, corrupt.data(), corrupt.size()) == 0); // CRC
  assert(feed(rx, f.wire, f.wireLength) == 1);
  corrupt.assign(f.wire, f.wire + f.wireLength);
  corrupt[9] = '!';
  assert(feed(rx, corrupt.data(), corrupt.size()) == 0);
  assert(feed(rx, f.wire, f.wireLength) == 1);
  const uint8_t oversized[] = {6, 9, '/', '/', '/', '/', '\n'};
  assert(feed(rx, oversized, sizeof(oversized)) == 0);
  assert(feed(rx, f.wire, f.wireLength) == 1);
  // A valid start marker must recover from a truncated or noisy frame.
  assert(feed(rx, f.wire, 8) == 0);
  assert(feed(rx, f.wire, f.wireLength) == 1);
  const Fixture& large = fixtures[120];
  assert(feed(rx, large.wire, 127, 0xfffffff0) == 0);
  assert(feed(rx, large.wire + 127, large.wireLength - 127,
              uint32_t(0xfffffff0 + SmpAssemblyTimeoutMs)) == 0);
  assert(feed(rx, large.wire, large.wireLength, 1000) == 1);
  // A continuation without a preceding start cannot complete a packet.
  rx.reset();
  assert(feed(rx, large.wire + 127, large.wireLength - 127) == 0);
  // Limit applies before writing a decoded byte.
  SmpSerialReceiver small(packet, 8);
  assert(feed(small, large.wire, large.wireLength) == 0);
  assert(feed(small, fixtures[0].wire, fixtures[0].wireLength) == 1);
  assert(guarded[0] == 0xa5 && guarded[sizeof(guarded) - 1] == 0x5a);
}

static void testHeader() {
  uint8_t message[10] = {10, 0, 0, 2, 1, 2, 99, 7, 0xa0, 0};
  SmpHeader header;
  assert(SmpHeader::parseRequest(message, sizeof(message), header) == SmpHeaderResult::Ok);
  assert(header.group == 258 && header.command == 7 && header.sequence == 99);
  uint8_t response[10] = {};
  assert(header.writeResponse(response, sizeof(response), 2));
  assert(response[0] == 11 && response[4] == 1 && response[5] == 2
         && response[6] == 99 && response[7] == 7 && response[3] == 2);
  assert(!header.writeResponse(response, sizeof(response), 3));
  message[0] = 2;
  assert(SmpHeader::parseRequest(message, sizeof(message), header) == SmpHeaderResult::TooOld);
  message[0] = 18;
  assert(SmpHeader::parseRequest(message, sizeof(message), header) == SmpHeaderResult::TooNew);
  message[0] = 9;
  assert(SmpHeader::parseRequest(message, sizeof(message), header) == SmpHeaderResult::Invalid);
  message[0] = 8;
  message[1] = 1;
  assert(SmpHeader::parseRequest(message, sizeof(message), header) == SmpHeaderResult::Invalid);
  message[1] = 0;
  message[3] = 3;
  assert(SmpHeader::parseRequest(message, sizeof(message), header) == SmpHeaderResult::Invalid);
}

static ServiceStatus handler(const ServiceRequest&, ServiceReply&, void*) {
  return ServiceStatus::ok();
}

static void testServices() {
  static const ServiceCommand commands[] = {{0, ServiceRead}, {5, ServiceRead | ServiceWrite}};
  static const ServiceDescriptor descriptor = {256, "org.example.demo", 1, 0, commands, 2};
  ServiceRegistry registry;
  assert(!registry.add(descriptor, nullptr, nullptr));
  assert(registry.add(descriptor, handler, nullptr));
  assert(!registry.add(descriptor, handler, nullptr));
  assert(registry.count() == 1 && registry.find(256) == registry.at(0));
  assert(!registry.find(65) && !registry.at(1));
  assert(registry.supports(descriptor, 0, 0));
  assert(!registry.supports(descriptor, 0, 2));
  assert(!registry.supports(descriptor, 5, 1));
  assert(registry.supports(descriptor, 5, 2));
  static const ServiceDescriptor reserved = {65, "org.example.bad", 1, 0, commands, 2};
  assert(!registry.add(reserved, handler, nullptr));
  static const ServiceCommand duplicate[] = {{1, 1}, {1, 2}};
  static const ServiceDescriptor bad = {257, "org.example.bad", 1, 0, duplicate, 2};
  assert(!registry.add(bad, handler, nullptr));
  static const ServiceDescriptor extra[] = {
    {257, "org.example.one", 1, 0, commands, 2},
    {258, "org.example.two", 1, 0, commands, 2},
    {259, "org.example.three", 1, 0, commands, 2},
    {260, "org.example.four", 1, 0, commands, 2}
  };
  for (unsigned i = 0; i < 3; ++i) assert(registry.add(extra[i], handler, nullptr));
  assert(registry.count() == 4 && !registry.add(extra[3], handler, nullptr));
  SmpDispatcher dispatcher(registry);
  SmpHeader header = {0, 1, 0, 256, 0, 0};
  const CommandRoute route = dispatcher.route(header, true, true);
  assert(route.kind == RouteKind::Application && route.service == registry.at(0));
  header.operation = 2;
  assert(dispatcher.route(header, true, true).kind == RouteKind::Unsupported);
  header.group = 64;
  header.command = 2;
  assert(dispatcher.route(header, true, true).kind == RouteKind::Gpio);
  assert(dispatcher.route(header, false, false).kind == RouteKind::Unsupported);
  header.command = 8; // Former GPIO RESET is not supported.
  assert(dispatcher.route(header, true, true).kind == RouteKind::Unsupported);
  header.group = 66;
  header.command = 2;
  assert(dispatcher.route(header, true, true).kind == RouteKind::Method);
  assert(dispatcher.route(header, true, false).kind == RouteKind::Unsupported);
  header.operation = 0;
  header.command = 0;
  assert(dispatcher.route(header, false, true).kind == RouteKind::Method);
  header.operation = 2;
  assert(dispatcher.route(header, false, true).kind == RouteKind::Unsupported);
  header.group = 0;
  header.command = 5; // OS reset is never exposed.
  assert(dispatcher.route(header, true, true).kind == RouteKind::Unsupported);
  uint16_t group;
  assert(dispatcher.groupCount(true, true) == 9 && dispatcher.groupCount(false, false) == 7);
  assert(dispatcher.groupAt(2, true, true, group) && group == 64);
  assert(dispatcher.groupAt(2, false, false, group) && group == 65);
  assert(dispatcher.groupAt(3, false, false, group) && group == 256);
  assert(!dispatcher.groupAt(65535, true, true, group));
  assert(dispatcher.groupAt(3, true, true, group) && group == 65);
  assert(dispatcher.groupAt(4, true, true, group) && group == 66);
  assert(dispatcher.groupAt(5, true, true, group) && group == 256);
  assert(dispatcher.groupAt(3, false, true, group) && group == 66);
  assert(dispatcher.groupAt(4, true, false, group) && group == 256);
  SmpSession session;
  const uint8_t token[] = {0, 1, 2, 3, 4, 5, 6, 7};
  const uint8_t other[] = {7, 6, 5, 4, 3, 2, 1, 0};
  assert(!session.matches(token, 8));
  assert(!session.establish(token, 7));
  assert(session.establish(token, 8) && session.matches(token, 8));
  assert(!session.matches(other, 8) && !session.matches(token, 7));
  assert(session.establish(other, 8) && !session.matches(token, 8));
  session.clear();
  assert(!session.matches(other, 8));
}

static ResourceStatus readResource(void*, bool&) {
  assert(false && "Discovery must not call the resource");
  return ResourceStatus::Failed;
}

static ResourceStatus configureResource(void*, ResourceMode, bool) {
  assert(false && "Registration must not configure hardware");
  return ResourceStatus::Failed;
}

static ResourceStatus writeResource(void*, bool) {
  assert(false && "Building a descriptor must not call a resource");
  return ResourceStatus::Failed;
}

static ResourceStatus analogResource(void*, uint16_t&) {
  assert(false && "Building a descriptor must not call a resource");
  return ResourceStatus::Failed;
}

static ResourceStatus pwmResource(void*, uint8_t) {
  assert(false && "Building a descriptor must not call a resource");
  return ResourceStatus::Failed;
}

static ResourceStatus releaseResource(void*) {
  assert(false && "Building a descriptor must not call a resource");
  return ResourceStatus::Failed;
}

static void testResourceBuilder() {
  static constexpr ResourceBuilder base("built");
  static constexpr ResourceDescriptor empty = base.build();
  static_assert(empty.name[0] == 'b' && empty.modes == 0
                && empty.configure == nullptr && empty.read == nullptr
                && empty.write == nullptr && empty.analog == nullptr
                && empty.pwm == nullptr && empty.release == nullptr,
                "Builder starts with no supported operations");

  static constexpr ResourceBuilder input = base.read(readResource);
  static constexpr ResourceDescriptor readOnly = input.build();
  static_assert(readOnly.read == readResource && readOnly.write == nullptr
                && readOnly.modes == 0 && readOnly.configure == nullptr,
                "Read builder sets only the read callback");

  // All operations, deliberately configured out of descriptor field order.
  static constexpr ResourceDescriptor all =
    input.release(releaseResource)
      .analogWrite(pwmResource)
      .configure(ResourceModeInput | ResourceModeInputPullUp | ResourceModeOutput,
                 configureResource)
      .analogRead(analogResource)
      .write(writeResource)
      .build();
  static_assert(all.modes == 7 && all.configure == configureResource
                && all.read == readResource && all.write == writeResource
                && all.analog == analogResource && all.pwm == pwmResource
                && all.release == releaseResource,
                "Every builder operation sets the correct field");

  // Legacy builder aliases must produce the exact same fields and remain constexpr.
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  static constexpr ResourceDescriptor legacy =
    input.analog(analogResource).pwm(pwmResource).build();
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
  static_assert(legacy.analog == all.analog && legacy.pwm == all.pwm
                && legacy.read == input.build().read && legacy.write == nullptr
                && legacy.configure == nullptr && legacy.modes == 0
                && legacy.release == nullptr,
                "Deprecated aliases set the same fields and preserve other callbacks");

  static constexpr ResourceDescriptor replaced =
    input.write(writeResource).read(nullptr).build();
  static_assert(replaced.read == nullptr && replaced.write == writeResource
                && input.build().read == readResource && input.build().write == nullptr
                && base.build().read == nullptr,
                "Replacing callbacks does not mutate an earlier builder");

  ResourceRegistry resources;
  assert(!resources.add(empty, nullptr));
  assert(ResourceRegistry::capabilities(readOnly) == 1);
  assert(ResourceRegistry::capabilities(replaced) == 2);
  assert(ResourceRegistry::capabilities(legacy) == 13);
  assert(ResourceRegistry::capabilities(all) == 255);
  assert(resources.add(all, &resources));
  assert(resources.find("built", 5)->descriptor == &all);
  assert(resources.at(0)->context == &resources);
  assert(!resources.add(readOnly, nullptr)); // Duplicate resource name.

  static constexpr ResourceDescriptor badMask =
    ResourceBuilder("invalid").configure(ResourceModeOutput, nullptr).build();
  assert(!resources.add(badMask, nullptr)); // Registration still validates modes.
}

static void testNamedRegistries() {
  ResourceRegistry resources;
  MethodRegistry methods;
  const ResourceDescriptor input = {
    "x", 0, nullptr, readResource, nullptr, nullptr, nullptr, nullptr
  };
  assert(ResourceRegistry::capabilities(input) == 1);
  assert(resources.add(input, &resources));
  assert(!resources.add(input, nullptr));
  assert(resources.find("x", 1) == resources.at(0));
  assert(resources.at(0)->context == &resources);
  assert(!resources.find("X", 1) && !resources.at(65535));
  ResourceDescriptor invalid = input;
  const char* const names[] = {nullptr, "", "-x", "bad name", "bad/name",
                               "abcdefghijklmnopqrstuvwxy", "bad\xc3\xa9"};
  for (const char* name : names) {
    invalid.name = name;
    assert(!resources.add(invalid, nullptr));
  }
  invalid.name = "other";
  invalid.read = nullptr;
  assert(!resources.add(invalid, nullptr)); // No callbacks.
  invalid.modes = ResourceModeInput;
  assert(!resources.add(invalid, nullptr)); // Mask without configure.
  invalid.configure = configureResource;
  invalid.modes = 0;
  assert(!resources.add(invalid, nullptr)); // Configure without mask.
  invalid.modes = 8;
  assert(!resources.add(invalid, nullptr)); // Unknown mode bits.
  const ResourceDescriptor configurable = {
    "abcdefghijklmnopqrstuvwx", ResourceModeInput | ResourceModeOutput,
    configureResource, readResource, nullptr, nullptr, nullptr, nullptr
  };
  assert(ResourceRegistry::capabilities(configurable) == 81);
  if (ResourceRegistry::Capacity > 1) {
    assert(resources.add(configurable, nullptr));
    assert(resources.find(configurable.name, 24) == resources.at(1));
  }
  // Capacity must reject further registrations without altering existing ones.
  ResourceDescriptor extra[ResourceRegistry::Capacity];
  char resourceNames[ResourceRegistry::Capacity][8];
  for (uint16_t i = 0; i < ResourceRegistry::Capacity; ++i) {
    snprintf(resourceNames[i], sizeof(resourceNames[i]), "r%u", unsigned(i));
    extra[i] = input;
    extra[i].name = resourceNames[i];
    const bool space = resources.count() < ResourceRegistry::Capacity;
    assert(resources.add(extra[i], nullptr) == space);
  }
  assert(resources.count() == ResourceRegistry::Capacity);
  assert(resources.at(0)->descriptor == &input);

  const MethodDescriptor method = {"x", ServiceRead};
  assert(methods.add(method, handler, &methods)); // Separate name namespace.
  assert(!methods.add(method, handler, nullptr));
  assert(methods.find("x", 1) == methods.at(0));
  assert(methods.at(0)->context == &methods);
  assert(!methods.find("X", 1) && !methods.at(65535));
  const MethodDescriptor invalidMethod[] = {
    {nullptr, ServiceRead}, {"bad name", ServiceRead}, {"both", ServiceRead | ServiceWrite},
    {"zero", 0}, {"bad", 4}
  };
  for (const MethodDescriptor& d : invalidMethod) assert(!methods.add(d, handler, nullptr));
  const MethodDescriptor noHandler = {"null", ServiceWrite};
  assert(!methods.add(noHandler, nullptr, nullptr));
  MethodDescriptor more[MethodRegistry::Capacity];
  char methodNames[MethodRegistry::Capacity][8];
  for (uint16_t i = 0; i < MethodRegistry::Capacity; ++i) {
    snprintf(methodNames[i], sizeof(methodNames[i]), "m%u", unsigned(i));
    more[i] = {methodNames[i], ServiceWrite};
    const bool space = methods.count() < MethodRegistry::Capacity;
    assert(methods.add(more[i], handler, nullptr) == space);
  }
  assert(methods.count() == MethodRegistry::Capacity);
  assert(methods.at(0)->descriptor == &method);
}

int main() {
  testFraming();
  testHeader();
  testServices();
  testResourceBuilder();
  testNamedRegistries();
  ArduinoSerialTransport serial;
  assert(!serial.begin(9600));
  assert(serial.begin(115200) && Serial.baud == 115200);
  assert(!serial.writeByte(42));
  Serial.capacity = 1;
  assert(serial.writeByte(42) && Serial.last == 42);
  serial.end();
  assert(!Serial.baud);
  puts("PinBridge foundation tests passed (121 independent SMP packet vectors, registries, resource builder, routing and backpressure).");
}
