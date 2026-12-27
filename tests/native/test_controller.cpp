#include "PinBridge.h"
#include "detail/CborMap.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <vector>

using namespace pinbridge::detail;

HardwareSerial Serial;
static unsigned mutations, reads;
static bool exampleSetup;
static uint8_t modes[22], levels[22], duties[22];
static unsigned long now;
unsigned long millis() { return now; }
void pinMode(uint8_t pin, uint8_t mode) {
  assert(exampleSetup && pin < 20);
  modes[pin] = mode;
  ++mutations;
}
void digitalWrite(uint8_t pin, uint8_t value) {
  assert(exampleSetup && pin < 20);
  levels[pin] = value;
  duties[pin] = 0;
  ++mutations;
}
int digitalRead(uint8_t pin) {
  assert(exampleSetup && pin < 20);
  ++reads;
  duties[pin] = 0;
  return levels[pin];
}
int analogRead(uint8_t pin) {
#if defined(ARDUINO_ARCH_ESP8266)
  assert(exampleSetup && pin == A0);
#else
  assert(exampleSetup && pin >= A0 && pin <= A7);
#endif
  return 723;
}
void analogWrite(uint8_t pin, int duty) {
  assert(exampleSetup && pin < 14 && duty > 0 && duty < 255);
  duties[pin] = uint8_t(duty);
  ++mutations;
}

using Bytes = std::vector<uint8_t>;

class Wire : public PinBridgeTransport {
public:
  Bytes input, output;
  size_t offset = 0;
  unsigned credit = 0, readCount = 0;
  bool active = false;
  bool begin(unsigned long baud) override {
    assert(baud == 115200);
    active = true;
    return true;
  }
  void end() override { active = false; }
  int readByte() override {
    if (offset == input.size()) return -1;
    ++readCount;
    return input[offset++];
  }
  bool writeByte(uint8_t b) override {
    if (!credit) return false;
    --credit;
    output.push_back(b);
    return true;
  }
};

static uint8_t sequence;
static unsigned transactions;

static Bytes frame(const Bytes& packet) {
  Wire wire;
  SmpSerialTransmitter tx;
  assert(tx.start(packet.data(), uint16_t(packet.size())));
  while (tx.busy()) {
    wire.credit = 64;
    tx.pump(wire, 64);
  }
  return wire.output;
}

// Framing already has independent Python-generated reference-vector tests.
// Here, exercise the complete controller with independently written CBOR bytes
// and verify response headers and complete serial packet reassembly.
static Bytes exchange(PinBridge& bridge, Wire& wire, uint8_t operation,
                      uint16_t group, uint8_t command, const Bytes& payload,
                      uint8_t version = 1) {
  const uint8_t seq = ++sequence;
  Bytes packet = {uint8_t((version << 3) | operation), 0,
                  uint8_t(payload.size() >> 8), uint8_t(payload.size()),
                  uint8_t(group >> 8), uint8_t(group), seq, command};
  packet.insert(packet.end(), payload.begin(), payload.end());
  wire.input = frame(packet);
  wire.offset = 0;
  wire.output.clear();
  uint8_t response[128];
  SmpSerialReceiver rx(response, sizeof(response));
  size_t read = 0;
  for (unsigned i = 0; i < 500; ++i) {
    wire.credit = 0; // no output permitted until after bounded input handling
    const unsigned before = wire.readCount;
    bridge.update();
    assert(wire.readCount - before <= 64);
    if (wire.offset != wire.input.size()) continue;
    wire.credit = 3; // deliberate transmit backpressure
    bridge.update();
    while (read < wire.output.size()) {
      if (rx.push(wire.output[read++], uint32_t(now))) {
        assert(read == wire.output.size());
        assert(rx.packetSize() >= 9);
        assert(response[0] == uint8_t((1 << 3) | (operation + 1)));
        assert(response[1] == 0 && response[2] == 0);
        assert(response[3] == rx.packetSize() - 8);
        assert(response[4] == uint8_t(group >> 8) && response[5] == uint8_t(group));
        assert(response[6] == seq && response[7] == command);
        ++transactions;
        return Bytes(response + 8, response + rx.packetSize());
      }
    }
    ++now;
  }
  assert(false && "No response");
  return {};
}

static void number(const Bytes& payload, const char* name, uint64_t expected) {
  CborMap map;
  uint64_t actual;
  assert(map.parse(payload.data(), payload.size()));
  if (!map.getUInt(name, actual) || actual != expected) {
    fprintf(stderr, "Transaction %u: expected %s=%llu, payload", transactions, name, (unsigned long long)expected);
    for (uint8_t byte : payload) fprintf(stderr, " %02x", byte);
    fputc(10, stderr);
  }
  assert(map.getUInt(name, actual) && actual == expected);
}

static void stringValue(const Bytes& payload, const char* name, const char* expected) {
  CborMap map;
  const char* actual;
  size_t size;
  assert(map.parse(payload.data(), payload.size()));
  assert(map.getText(name, actual, size));
  assert(size == strlen(expected) && !memcmp(actual, expected, size));
}

static void grouped(const Bytes& payload, uint16_t group, uint16_t code) {
  // Independently decode the prescribed nested SMP v2 error shape.
  CborParser parser;
  CborValue root, it, error, item;
  uint64_t actual;
  assert(cbor_parser_init(payload.data(), payload.size(), 0, &parser, &root) == CborNoError);
  assert(cbor_value_is_map(&root));
  assert(cbor_value_map_find_value(&root, "err", &error) == CborNoError);
  assert(cbor_value_is_map(&error));
  assert(cbor_value_map_find_value(&error, "group", &item) == CborNoError);
  assert(cbor_value_get_uint64(&item, &actual) == CborNoError && actual == group);
  assert(cbor_value_map_find_value(&error, "rc", &item) == CborNoError);
  assert(cbor_value_get_uint64(&item, &actual) == CborNoError && actual == code);
  assert(cbor_value_enter_container(&root, &it) == CborNoError);
  assert(cbor_value_advance(&it) == CborNoError); // key
  assert(cbor_value_advance(&it) == CborNoError); // nested value
  assert(cbor_value_at_end(&it));
}

static const Bytes empty = {0xa0};
static const uint8_t token[] = {0, 1, 2, 3, 4, 5, 6, 7};
static Bytes withSid(uint8_t fields, const Bytes& args = {}, uint8_t last = 7) {
  Bytes result = {uint8_t(0xa0 + fields + 1), 0x63, 's', 'i', 'd', 0x48,
                  0, 1, 2, 3, 4, 5, 6, last};
  result.insert(result.end(), args.begin(), args.end());
  return result;
}

static void sid(const Bytes& payload, uint8_t last = 7) {
  CborMap map;
  const uint8_t* value;
  size_t size;
  assert(map.parse(payload.data(), payload.size()));
  assert(map.getBytes("sid", value, size) && size == 8);
  assert(!memcmp(value, token, 7) && value[7] == last);
}

static unsigned calls;
static ServiceStatus handler(const ServiceRequest& request, ServiceReply& reply, void* context) {
  assert(context == &calls && !request.has("sid"));
  ++calls;
  uint64_t value;
  switch (request.command()) {
    case 0:
      assert(request.operation() == 0);
      assert(request.fieldCount() == 0);
      assert(reply.putInt("temperature", -237));
      assert(reply.putBool("ready", true));
      assert(reply.putText("unit", "C", 1));
      assert(reply.putBytes("raw", token, sizeof(token)));
      return ServiceStatus::ok();
    case 1:
      assert(request.operation() == 2);
      if (request.fieldCount() != 1 || !request.getUInt("n", value))
        return ServiceStatus::managementError(3);
      assert(reply.putUInt("n", value));
      return ServiceStatus::ok();
    case 2:
      return ServiceStatus::serviceError(42);
    case 3: {
      char text[120] = {};
      assert(!reply.putText("big", text, sizeof(text)));
      return ServiceStatus::ok();
    }
    case 4:
      assert(!reply.putUInt("sid", 0));
      return ServiceStatus::ok();
    case 5:
      reply.putBool("same", true);
      reply.putBool("same", false);
      return ServiceStatus::ok();
    case 6: {
      const char* text;
      size_t size;
      assert(request.has("method") && request.getText("method", text, size));
      assert(request.fieldCount() == 1 && reply.putText("method", text, size));
      return ServiceStatus::ok();
    }
  }
  return ServiceStatus::managementError(8);
}

// Providers expose application state, not physical pin numbers. Any direct
// Arduino GPIO call outside the sample sketch setup fails the mock assertions.
struct ResourceState {
  unsigned calls = 0;
  bool configured = false;
  ResourceMode mode = ResourceMode::Input;
  bool level = false;
  uint8_t duty = 0;
  uint16_t analogue = 723;
  ResourceStatus status = ResourceStatus::Ok;
};

static ResourceStatus readResource(void* context, bool& value) {
  ResourceState& state = *static_cast<ResourceState*>(context);
  ++state.calls;
  value = state.level;
  return state.status;
}

static ResourceStatus writeResource(void* context, bool value) {
  ResourceState& state = *static_cast<ResourceState*>(context);
  ++state.calls;
  state.level = value;
  return state.status;
}

static ResourceStatus configureChannel(void* context, ResourceMode mode, bool initial) {
  ResourceState& state = *static_cast<ResourceState*>(context);
  ++state.calls;
  state.configured = true;
  state.mode = mode;
  state.level = initial;
  state.duty = 0;
  return state.status;
}

static ResourceStatus readChannel(void* context, bool& value) {
  ResourceState& state = *static_cast<ResourceState*>(context);
  ++state.calls;
  if (!state.configured) return ResourceStatus::NotConfigured;
  if (state.duty) return ResourceStatus::WrongMode;
  value = state.level;
  return state.status;
}

static ResourceStatus writeChannel(void* context, bool value) {
  ResourceState& state = *static_cast<ResourceState*>(context);
  ++state.calls;
  if (!state.configured) return ResourceStatus::NotConfigured;
  if (state.mode != ResourceMode::Output) return ResourceStatus::WrongMode;
  state.level = value;
  return state.status;
}

static ResourceStatus analogChannel(void* context, uint16_t& value) {
  ResourceState& state = *static_cast<ResourceState*>(context);
  ++state.calls;
  value = state.analogue;
  return state.status;
}

static ResourceStatus pwmChannel(void* context, uint8_t duty) {
  ResourceState& state = *static_cast<ResourceState*>(context);
  ++state.calls;
  if (!state.configured) return ResourceStatus::NotConfigured;
  if (state.mode != ResourceMode::Output) return ResourceStatus::WrongMode;
  state.duty = duty;
  return state.status;
}

static ResourceStatus releaseChannel(void* context) {
  ResourceState& state = *static_cast<ResourceState*>(context);
  ++state.calls;
  state.configured = false;
  state.duty = 0;
  return state.status;
}

struct MethodState {
  unsigned calls = 0;
  uint64_t threshold = 0;
};

static void methodView(const ServiceRequest& request) {
  uint64_t n;
  const char* text;
  size_t length;
  assert(request.command() == 2);
  assert(!request.has("sid") && !request.has("method")
         && !request.has("rc") && !request.has("err"));
  assert(!request.getUInt("sid", n) && !request.getText("method", text, length));
}

static ServiceStatus setThreshold(const ServiceRequest& request, ServiceReply&, void* context) {
  methodView(request);
  assert(request.operation() == 2);
  MethodState& state = *static_cast<MethodState*>(context);
  ++state.calls;
  uint64_t value;
  if (request.fieldCount() != 1 || !request.getUInt("value", value) || value > 1023) {
    return ServiceStatus::serviceError(256);
  }
  state.threshold = value;
  return ServiceStatus::ok();
}

static ServiceStatus getThreshold(const ServiceRequest& request, ServiceReply& reply, void* context) {
  methodView(request);
  assert(request.operation() == 0 && request.fieldCount() == 0);
  MethodState& state = *static_cast<MethodState*>(context);
  ++state.calls;
  assert(reply.putUInt("value", state.threshold));
  return ServiceStatus::ok();
}

static ServiceStatus resetThreshold(const ServiceRequest& request, ServiceReply&, void* context) {
  methodView(request);
  assert(request.operation() == 2 && request.fieldCount() == 0);
  MethodState& state = *static_cast<MethodState*>(context);
  ++state.calls;
  state.threshold = 0;
  return ServiceStatus::ok();
}

static ServiceStatus probe(const ServiceRequest& request, ServiceReply& reply, void* context) {
  methodView(request);
  MethodState& state = *static_cast<MethodState*>(context);
  ++state.calls;
  uint64_t n;
  if (!request.getUInt("case", n)) return ServiceStatus::managementError(3);
  switch (n) {
    case 0: {
      bool b;
      int64_t i;
      const char* text;
      const uint8_t* raw;
      size_t length;
      assert(request.fieldCount() == 5 && request.getBool("b", b) && b);
      assert(request.getInt("i", i) && i == -25);
      assert(request.getText("text", text, length) && length == 2 && !memcmp(text, "hi", 2));
      assert(request.getBytes("raw", raw, length) && length == 2 && raw[0] == 0 && raw[1] == 255);
      assert(reply.putBool("b", b) && reply.putInt("i", i));
      assert(reply.putText("text", text, 2) && reply.putBytes("raw", raw, 2));
      break;
    }
    case 1: assert(!reply.putUInt("method", 1)); break;
    case 2: return ServiceStatus::serviceError(1);
    case 3: {
      char text[120] = {};
      assert(!reply.putText("big", text, sizeof(text)));
      break;
    }
    case 4:
      assert(reply.putUInt("duplicate", 1));
      assert(reply.putUInt("duplicate", 2));
      break;
    case 5: assert(!reply.putBool("rc", false)); break;
    case 6: assert(!reply.putBool("sid", false)); break;
    case 7: assert(!reply.putBool("err", false)); break;
    default: return ServiceStatus::managementError(3);
  }
  return ServiceStatus::ok();
}

// Construct wire fields independently of TinyCBOR's encoder.
static Bytes textField(const char* key, const char* value) {
  Bytes bytes = {uint8_t(0x60 | strlen(key))};
  assert(strlen(key) < 24 && strlen(value) <= 24);
  bytes.insert(bytes.end(), key, key + strlen(key));
  if (strlen(value) == 24) {
    bytes.push_back(0x78);
    bytes.push_back(24);
  } else {
    bytes.push_back(uint8_t(0x60 | strlen(value)));
  }
  bytes.insert(bytes.end(), value, value + strlen(value));
  return bytes;
}

static Bytes joined(Bytes first, const Bytes& second) {
  first.insert(first.end(), second.begin(), second.end());
  return first;
}

static Bytes uintField(const char* key, uint64_t value) {
  assert(strlen(key) < 24);
  Bytes bytes = {uint8_t(0x60 | strlen(key))};
  bytes.insert(bytes.end(), key, key + strlen(key));
  if (value < 24) bytes.push_back(uint8_t(value));
  else {
    const unsigned length = value <= 255 ? 1 : value <= 65535 ? 2
        : value <= UINT32_MAX ? 4 : 8;
    bytes.push_back(length == 1 ? 0x18 : length == 2 ? 0x19 : length == 4 ? 0x1a : 0x1b);
    for (unsigned i = length; i > 0; --i) bytes.push_back(uint8_t(value >> ((i - 1) * 8)));
  }
  return bytes;
}

static void cborTests() {
  CborMap map;
  const Bytes good = {0xbf, 0x61, 'd', 0x62, 'h', 'i', 0x61, 'b', 0xf5,
                      0x61, 'n', 0x38, 24, 0xff};
  assert(map.parse(good.data(), good.size()));
  bool b;
  int64_t n;
  assert(map.getBool("b", b) && b && map.getInt("n", n) && n == -25);
  stringValue(good, "d", "hi");
  const Bytes bad[] = {
    {}, {0xa0, 0}, {0xa1}, {0xbf, 0x61, 'x', 0xff},
    {0xa2, 0x61, 'x', 0, 0x61, 'x', 1},
    {0xa1, 0x61, 'x', 0x81, 0}, {0xa1, 0x61, 'x', 0xa0},
    {0xa1, 0x61, 'x', 0xc0, 0}, {0xa1, 0x61, 'x', 0xf6},
    {0xa1, 0x61, 'x', 0x7f, 0x61, 'a', 0xff},
    {0xa1, 0x61, 'x', 0x62, 0xc0, 0xaf},
    {0xa1, 0x61, 'x', 0x5a, 0xff, 0xff, 0xff, 0xff},
    {0xa1, 0x61, 'x', 0x1b, 0xff}, {0xa1, 1, 2}
  };
  for (const Bytes& p : bad) assert(!map.parse(p.data(), p.size()));
  uint32_t random = 0x12345678;
  uint8_t buffer[120];
  for (unsigned i = 0; i < 10000; ++i) {
    size_t length = i % sizeof(buffer) + 1;
    for (size_t j = 0; j < length; ++j) {
      random = random * 1664525u + 1013904223u;
      buffer[j] = uint8_t(random >> 24);
    }
    buffer[0] = uint8_t(0xa0 | (buffer[0] & 31));
    map.parse(buffer, length); // malformed-input safety under sanitizers
  }
}

void setup();
void loop();
ResourceStatus readSwitch(void*, bool& value);
ResourceStatus writeLed(void*, bool value);

int main() {
  exampleSetup = true;
  setup();
  exampleSetup = false;
  assert(Serial.baud == 115200);
  loop();
  assert(Serial.last == 0);
#if defined(ARDUINO_ARCH_ESP8266)
  const uint8_t switchPin = 4, ledOn = LOW, ledOff = HIGH;
  assert(!Serial.debugOutput);
#else
  const uint8_t switchPin = 2, ledOn = HIGH, ledOff = LOW;
#endif
  assert(mutations == 3 && modes[switchPin] == INPUT_PULLUP && modes[LED_BUILTIN] == OUTPUT);
  assert(levels[LED_BUILTIN] == ledOff && switchPin != LED_BUILTIN);
  exampleSetup = true;
  bool switchValue = false;
  levels[switchPin] = HIGH;
  assert(readSwitch(nullptr, switchValue) == ResourceStatus::Ok && switchValue);
  levels[switchPin] = LOW;
  assert(readSwitch(nullptr, switchValue) == ResourceStatus::Ok && !switchValue);
  assert(writeLed(nullptr, true) == ResourceStatus::Ok && levels[LED_BUILTIN] == ledOn);
  assert(writeLed(nullptr, false) == ResourceStatus::Ok && levels[LED_BUILTIN] == ledOff);
  exampleSetup = false;
  const unsigned initialMutations = mutations, initialReads = reads;
  cborTests();

  Wire wire;
  PinBridge bridge(wire);
  ResourceState button, led, channel;
  MethodState app;
  static const ResourceDescriptor buttonResource = {
    "button", 0, nullptr, readResource, nullptr, nullptr, nullptr, nullptr
  };
  static const ResourceDescriptor ledResource = {
    "led", 0, nullptr, nullptr, writeResource, nullptr, nullptr, nullptr
  };
  static const ResourceDescriptor channelResource = {
    "channel", ResourceModeInput | ResourceModeOutput, configureChannel,
    readChannel, writeChannel, analogChannel, pwmChannel, releaseChannel
  };
  static const ResourceDescriptor longNameResource = {
    "abcdefghijklmnopqrstuvwx", 0, nullptr, readResource, nullptr, nullptr, nullptr, nullptr
  };
  static const MethodDescriptor setMethod = {"setThreshold", ServiceWrite};
  static const MethodDescriptor getMethod = {"getThreshold", ServiceRead};
  static const MethodDescriptor probeMethod = {"probe", ServiceWrite};
  static const MethodDescriptor resetMethod = {"reset", ServiceWrite};
  static const ServiceCommand commands[] = {{0, ServiceRead}, {1, ServiceWrite},
    {2, ServiceRead}, {3, ServiceRead}, {4, ServiceRead}, {5, ServiceRead}, {6, ServiceRead}};
  static const ServiceDescriptor descriptor = {256, "org.example.sensor", 2, 3, commands, 7};

  // No built-in GPIO or method service exists without explicit registration.
  assert(bridge.begin());
  number(exchange(bridge, wire, 0, 10, 0, empty), "count", 3);
  number(exchange(bridge, wire, 0, 64, 0, empty), "rc", 8);
  number(exchange(bridge, wire, 0, 66, 0, empty), "rc", 8);
  number(exchange(bridge, wire, 0, 65, 2, {0xa1, 0x65, 'g','r','o','u','p', 0x18,64}), "rc", 5);
  number(exchange(bridge, wire, 0, 65, 2, {0xa1, 0x65, 'g','r','o','u','p', 0x18,66}), "rc", 5);
  bridge.end();

  assert(bridge.registerService(descriptor, handler, &calls));
  assert(bridge.registerResource(buttonResource, &button));
  assert(bridge.registerResource(ledResource, &led));
  assert(bridge.registerResource(channelResource, &channel));
  assert(bridge.registerResource(longNameResource, &button));
  assert(!bridge.registerResource(buttonResource, &button));
  assert(bridge.registerMethod(setMethod, setThreshold, &app));
  assert(bridge.registerMethod(getMethod, getThreshold, &app));
  assert(bridge.registerMethod(probeMethod, probe, &app));
  assert(!bridge.registerMethod(setMethod, setThreshold, &app));
  assert(bridge.setApplicationInfo("Test sketch", "0.1"));
  assert(!bridge.begin(9600) && !wire.active);
  assert(bridge.begin() && wire.active && !bridge.begin());
  assert(!bridge.setApplicationInfo("wrong", "1"));
  assert(!bridge.registerService(descriptor, handler));
  assert(!bridge.registerResource(buttonResource, &button));
  assert(!bridge.registerMethod(setMethod, setThreshold, &app));
  wire.output.clear();
  bridge.update();
  assert(wire.output.empty() && mutations == initialMutations);

  stringValue(exchange(bridge, wire, 2, 0, 0, {0xa1, 0x61, 'd', 0x62, 'h', 'i'}), "r", "hi");
  Bytes response = exchange(bridge, wire, 0, 0, 6, empty);
  number(response, "buf_size", 128);
  number(response, "buf_count", 1);
  number(exchange(bridge, wire, 0, 10, 0, empty), "count", 6);
  response = exchange(bridge, wire, 0, 10, 1, empty);
  const Bytes groups = {0xbf, 0x66, 'g', 'r', 'o', 'u', 'p', 's', 0x86,
                        0, 10, 0x18, 64, 0x18, 65, 0x18, 66, 0x19, 1, 0, 0xff};
  assert(response == groups);
  number(exchange(bridge, wire, 0, 10, 2, empty), "group", 0);
  number(exchange(bridge, wire, 0, 10, 2, joined({0xa1}, uintField("index", 5))), "group", 256);
  response = exchange(bridge, wire, 0, 65, 0, empty);
#if defined(ARDUINO_ARCH_ESP8266)
  stringValue(response, "arch", "ESP8266");
#else
  stringValue(response, "arch", "AVR");
#endif
  stringValue(response, "lib", "0.2.0");
  CborMap device;
  assert(device.parse(response.data(), response.size()) && device.count() == 2);
  assert(!device.has("profile") && !device.has("rev"));
  response = exchange(bridge, wire, 0, 65, 1, empty);
  stringValue(response, "app", "Test sketch");
  stringValue(response, "appver", "0.1");
  response = exchange(bridge, wire, 0, 65, 2, joined({0xa1}, uintField("group", 256)));
  stringValue(response, "name", "org.example.sensor");
  number(response, "major", 2);
  number(response, "minor", 3);
  response = exchange(bridge, wire, 0, 65, 2, joined({0xa1}, uintField("group", 64)));
  stringValue(response, "name", "org.pinbridge.gpio");
  number(response, "major", 2);
  response = exchange(bridge, wire, 0, 65, 2, joined({0xa1}, uintField("group", 65)));
  stringValue(response, "name", "org.pinbridge.metadata");
  number(response, "major", 2);
  response = exchange(bridge, wire, 0, 65, 2, joined({0xa1}, uintField("group", 66)));
  stringValue(response, "name", "org.pinbridge.methods");
  number(response, "major", 1);
  number(response, "minor", 0);
  number(exchange(bridge, wire, 0, 0, 6, empty, 0), "rc", 12);
  number(exchange(bridge, wire, 0, 0, 6, empty, 2), "rc", 13);
  number(exchange(bridge, wire, 0, 100, 0, empty), "rc", 8);
  number(exchange(bridge, wire, 0, 0, 6, {0xa0, 0}), "rc", 3);
  grouped(exchange(bridge, wire, 0, 64, 0, empty), 65, 1);
  grouped(exchange(bridge, wire, 0, 66, 0, empty), 65, 1);
  grouped(exchange(bridge, wire, 0, 256, 0, withSid(0)), 65, 1);
  assert(!calls && !button.calls && !led.calls && !channel.calls && !app.calls);
  sid(exchange(bridge, wire, 2, 65, 3, withSid(0)));

  response = exchange(bridge, wire, 0, 64, 0, withSid(0));
  sid(response);
  number(response, "count", 4);
  response = exchange(bridge, wire, 0, 64, 1, withSid(1, uintField("index", 0)));
  stringValue(response, "name", "button");
  number(response, "caps", 1);
  response = exchange(bridge, wire, 0, 64, 1, withSid(1, uintField("index", 1)));
  stringValue(response, "name", "led");
  number(response, "caps", 2);
  response = exchange(bridge, wire, 0, 64, 1, withSid(1, uintField("index", 2)));
  stringValue(response, "name", "channel");
  number(response, "caps", 223);
  response = exchange(bridge, wire, 0, 64, 1, withSid(1, uintField("index", 3)));
  stringValue(response, "name", longNameResource.name);
  grouped(exchange(bridge, wire, 0, 64, 1, withSid(1, uintField("index", UINT64_MAX))), 64, 1);

  const Bytes buttonName = textField("name", "button");
  const Bytes ledName = textField("name", "led");
  const Bytes channelName = textField("name", "channel");
  const Bytes channelMode = joined(channelName, uintField("mode", 2));
  const Bytes setLed = joined(ledName, uintField("value", 1));
  number(exchange(bridge, wire, 0, 64, 3, withSid(1, uintField("pin", 3))), "rc", 3);
  grouped(exchange(bridge, wire, 0, 64, 3, withSid(1, textField("name", "missing"))), 64, 1);
  number(exchange(bridge, wire, 0, 64, 3, withSid(1, textField("name", "-bad"))), "rc", 3);
  number(exchange(bridge, wire, 0, 64, 3, withSid(1,
         {0x64,'n','a','m','e',0x63,'a',0,'b'})), "rc", 3);
  number(exchange(bridge, wire, 0, 64, 3, withSid(2, joined(buttonName, buttonName))), "rc", 3);
  grouped(exchange(bridge, wire, 2, 64, 2, withSid(2, channelMode, 8)), 65, 1);
  number(exchange(bridge, wire, 2, 64, 2, withSid(3, joined(channelMode, uintField("extra", 0)))), "rc", 3);
  grouped(exchange(bridge, wire, 2, 64, 2, withSid(2, joined(channelName, uintField("mode", 3)))), 64, 4);
  grouped(exchange(bridge, wire, 2, 64, 2, withSid(2, joined(channelName, uintField("mode", 1)))), 64, 3);
  grouped(exchange(bridge, wire, 2, 64, 2, withSid(3,
          joined(joined(channelName, uintField("mode", 0)), uintField("value", 1)))), 64, 5);
  grouped(exchange(bridge, wire, 2, 64, 4, withSid(2, joined(ledName, uintField("value", UINT64_MAX)))), 64, 5);
  number(exchange(bridge, wire, 2, 64, 4, withSid(2,
         joined(ledName, {0x65,'v','a','l','u','e',0xf5}))), "rc", 3);
  grouped(exchange(bridge, wire, 2, 64, 6, withSid(2, joined(channelName, uintField("duty", 256)))), 64, 5);
  grouped(exchange(bridge, wire, 2, 64, 2, withSid(2, joined(buttonName, uintField("mode", 0)))), 64, 3);
  grouped(exchange(bridge, wire, 2, 64, 4, withSid(2, joined(buttonName, uintField("value", 1)))), 64, 3);
  grouped(exchange(bridge, wire, 0, 64, 3, withSid(1, ledName)), 64, 3);
  grouped(exchange(bridge, wire, 2, 64, 7, withSid(1, ledName)), 64, 3);
  number(exchange(bridge, wire, 2, 64, 8, withSid(0)), "rc", 8);
  assert(!button.calls && !led.calls && !channel.calls);
  // Fixed resource reads expose current application state, without MODE.
  number(exchange(bridge, wire, 0, 64, 3, withSid(1, buttonName)), "value", 0);
  button.level = true; // Independent local sampling/state change.
  number(exchange(bridge, wire, 0, 64, 3, withSid(1, buttonName)), "value", 1);
  number(exchange(bridge, wire, 0, 64, 3, withSid(1, textField("name", longNameResource.name))), "value", 1);
  sid(exchange(bridge, wire, 2, 64, 4, withSid(2, setLed)));
  assert(button.calls == 3 && led.calls == 1 && led.level);
  grouped(exchange(bridge, wire, 0, 64, 3, withSid(1, channelName)), 64, 6);
  assert(channel.calls == 1 && !channel.configured);
  sid(exchange(bridge, wire, 2, 64, 2, withSid(3, joined(channelMode, uintField("value", 1)))));
  assert(channel.configured && channel.mode == ResourceMode::Output && channel.level && channel.calls == 2);
  sid(exchange(bridge, wire, 2, 64, 2, withSid(2, channelMode)));
  assert(!channel.level && channel.calls == 3);
  sid(exchange(bridge, wire, 2, 64, 4, withSid(2, joined(channelName, uintField("value", 1)))));
  number(exchange(bridge, wire, 0, 64, 3, withSid(1, channelName)), "value", 1);
  sid(exchange(bridge, wire, 2, 64, 6, withSid(2, joined(channelName, uintField("duty", 255)))));
  grouped(exchange(bridge, wire, 0, 64, 3, withSid(1, channelName)), 64, 7);
  assert(channel.duty == 255 && channel.calls == 7);
  number(exchange(bridge, wire, 0, 64, 5, withSid(1, channelName)), "value", 723);
  channel.analogue = 1024;
  grouped(exchange(bridge, wire, 0, 64, 5, withSid(1, channelName)), 64, 8);
  channel.status = ResourceStatus::Busy;
  grouped(exchange(bridge, wire, 0, 64, 5, withSid(1, channelName)), 64, 9);
  channel.status = static_cast<ResourceStatus>(2);
  grouped(exchange(bridge, wire, 0, 64, 5, withSid(1, channelName)), 64, 8);
  channel.status = ResourceStatus::Ok;
  assert(channel.calls == 11);

  response = exchange(bridge, wire, 0, 66, 0, withSid(0));
  number(response, "count", 3);
  response = exchange(bridge, wire, 0, 66, 1, withSid(1, uintField("index", 0)));
  stringValue(response, "name", "setThreshold");
  number(response, "ops", ServiceWrite);
  response = exchange(bridge, wire, 0, 66, 1, withSid(1, uintField("index", 1)));
  stringValue(response, "name", "getThreshold");
  number(response, "ops", ServiceRead);
  grouped(exchange(bridge, wire, 0, 66, 1, withSid(1, uintField("index", 3))), 66, 1);
  const Bytes setName = textField("method", "setThreshold");
  const Bytes getName = textField("method", "getThreshold");
  const Bytes probeName = textField("method", "probe");
  const Bytes setArgs = joined(setName, uintField("value", 42));
  grouped(exchange(bridge, wire, 2, 66, 2, withSid(2, setArgs, 8)), 65, 1);
  grouped(exchange(bridge, wire, 2, 66, 2, withSid(1, textField("method", "unknown"))), 66, 1);
  number(exchange(bridge, wire, 2, 66, 2, withSid(1, textField("method", "bad name"))), "rc", 3);
  number(exchange(bridge, wire, 0, 66, 2, withSid(2, setArgs)), "rc", 8);
  number(exchange(bridge, wire, 2, 66, 2, withSid(1, getName)), "rc", 8);
  number(exchange(bridge, wire, 2, 66, 2, withSid(2, joined(setName, setName))), "rc", 3);
  number(exchange(bridge, wire, 2, 66, 2, withSid(3, joined(setArgs, uintField("rc", 1)))), "rc", 3);
  number(exchange(bridge, wire, 2, 66, 2, withSid(3, joined(setArgs, uintField("err", 1)))), "rc", 3);
  assert(!app.calls);
  sid(exchange(bridge, wire, 2, 66, 2, withSid(2, setArgs)));
  number(exchange(bridge, wire, 0, 66, 2, withSid(1, getName)), "value", 42);
  grouped(exchange(bridge, wire, 2, 66, 2, withSid(1, setName)), 66, 256);
  grouped(exchange(bridge, wire, 2, 66, 2, withSid(2, joined(setName, uintField("value", 1024)))), 66, 256);
  assert(app.calls == 4 && app.threshold == 42);
  Bytes probeArgs = joined(probeName, uintField("case", 0));
  probeArgs = joined(probeArgs, {0x61,'b',0xf5,0x61,'i',0x38,24,
                                0x64,'t','e','x','t',0x62,'h','i',0x63,'r','a','w',0x42,0,255});
  response = exchange(bridge, wire, 2, 66, 2, withSid(6, probeArgs));
  sid(response);
  CborMap result;
  int64_t v;
  bool b;
  const uint8_t* raw;
  size_t rawSize;
  assert(result.parse(response.data(), response.size()));
  assert(result.getBool("b", b) && b && result.getInt("i", v) && v == -25);
  assert(result.getBytes("raw", raw, rawSize) && rawSize == 2 && raw[0] == 0 && raw[1] == 255);
  stringValue(response, "text", "hi");
  for (uint8_t i = 1; i <= 7; ++i) {
    number(exchange(bridge, wire, 2, 66, 2, withSid(2, joined(probeName, uintField("case", i)))),
           "rc", i == 3 ? 7 : 3);
  }
  assert(app.calls == 12);

  // Session replacement and shutdown do not invoke implicit cleanup.
  sid(exchange(bridge, wire, 2, 65, 3, withSid(0, {}, 8)), 8);
  assert(channel.configured && channel.duty == 255 && channel.calls == 11 && app.calls == 12);
  grouped(exchange(bridge, wire, 2, 64, 7, withSid(1, channelName)), 65, 1);
  grouped(exchange(bridge, wire, 2, 66, 2, withSid(2, setArgs)), 65, 1);
  sid(exchange(bridge, wire, 2, 64, 7, withSid(1, channelName, 8)), 8);
  assert(!channel.configured && channel.duty == 0 && channel.calls == 12);

  // Existing custom service behavior is preserved.
  response = exchange(bridge, wire, 0, 256, 0, withSid(0, {}, 8));
  sid(response, 8);
  int64_t temperature;
  bool ready;
  assert(result.parse(response.data(), response.size()));
  assert(result.getInt("temperature", temperature) && temperature == -237);
  assert(result.getBool("ready", ready) && ready);
  stringValue(response, "unit", "C");
  number(exchange(bridge, wire, 2, 256, 1, withSid(1, {0x61, 'n', 0x18, 42}, 8)), "n", 42);
  grouped(exchange(bridge, wire, 0, 256, 2, withSid(0, {}, 8)), 256, 42);
  number(exchange(bridge, wire, 0, 256, 3, withSid(0, {}, 8)), "rc", 7);
  number(exchange(bridge, wire, 0, 256, 4, withSid(0, {}, 8)), "rc", 3);
  number(exchange(bridge, wire, 0, 256, 5, withSid(0, {}, 8)), "rc", 3);
  stringValue(exchange(bridge, wire, 0, 256, 6,
         withSid(1, textField("method", "custom"), 8)), "method", "custom");
  assert(calls == 7);

  sid(exchange(bridge, wire, 2, 64, 2, withSid(2, channelMode, 8)), 8);
  assert(channel.calls == 13 && channel.configured);
  bridge.end();
  assert(!wire.active && channel.configured && channel.calls == 13 && app.calls == 12);
  assert(bridge.begin());
  grouped(exchange(bridge, wire, 0, 256, 0, withSid(0, {}, 8)), 65, 1);
  grouped(exchange(bridge, wire, 0, 66, 0, withSid(0, {}, 8)), 65, 1);
  sid(exchange(bridge, wire, 2, 65, 3, withSid(0)));
  number(exchange(bridge, wire, 0, 66, 0, withSid(0)), "count", 3);
  number(exchange(bridge, wire, 0, 64, 0, withSid(0)), "count", 4);
  number(exchange(bridge, wire, 0, 66, 2, withSid(1, getName)), "value", 42);
  bridge.end();
  assert(channel.configured && channel.calls == 13 && app.calls == 13);
  // A methods-only controller can invoke a zero-argument mutation without GPIO.
  {
    Wire methodWire;
    PinBridge methodOnly(methodWire);
    assert(methodOnly.registerMethod(resetMethod, resetThreshold, &app));
    assert(methodOnly.begin());
    number(exchange(methodOnly, methodWire, 0, 10, 0, empty), "count", 4);
    number(exchange(methodOnly, methodWire, 0, 64, 0, empty), "rc", 8);
    sid(exchange(methodOnly, methodWire, 2, 65, 3, withSid(0)));
    number(exchange(methodOnly, methodWire, 0, 66, 0, withSid(0)), "count", 1);
    sid(exchange(methodOnly, methodWire, 2, 66, 2, withSid(1, textField("method", "reset"))));
    assert(app.calls == 14 && app.threshold == 0);
    methodOnly.end();
  }
  // Conversely, a resources-only server has no named method group.
  {
    Wire resourceWire;
    PinBridge resourceOnly(resourceWire);
    assert(resourceOnly.registerResource(buttonResource, &button));
    assert(resourceOnly.begin());
    number(exchange(resourceOnly, resourceWire, 0, 10, 0, empty), "count", 4);
    number(exchange(resourceOnly, resourceWire, 0, 66, 0, empty), "rc", 8);
    sid(exchange(resourceOnly, resourceWire, 2, 65, 3, withSid(0)));
    number(exchange(resourceOnly, resourceWire, 0, 64, 3, withSid(1, buttonName)), "value", 1);
    resourceOnly.end();
  }
  assert(mutations == initialMutations && reads == initialReads);
  printf("PASS: %u wire transactions and 10000 malformed-input trials\n", transactions);
}
