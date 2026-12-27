#include "PinBridge.h"
#include "detail/CborMap.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <vector>

using namespace pinbridge::detail;

HardwareSerial Serial;
static unsigned mutations, reads;
static uint8_t modes[22], levels[22], duties[22];
static unsigned long now;
unsigned long millis() { return now; }
void pinMode(uint8_t pin, uint8_t mode) {
  assert(pin < 20);
  modes[pin] = mode;
  ++mutations;
}
void digitalWrite(uint8_t pin, uint8_t value) {
  assert(pin < 20);
  levels[pin] = value;
  duties[pin] = 0;
  ++mutations;
}
int digitalRead(uint8_t pin) {
  assert(pin < 20);
  ++reads;
  duties[pin] = 0;
  return levels[pin];
}
int analogRead(uint8_t pin) {
  assert(pin >= A0 && pin <= A7);
  return 723;
}
void analogWrite(uint8_t pin, int duty) {
  assert(pin < 14 && duty > 0 && duty < 255);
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
  }
  return ServiceStatus::managementError(8);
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

int main() {
  setup();
  assert(Serial.baud == 115200);
  loop();
  assert(Serial.last == 0);
  cborTests();
  Wire wire;
  PinBridge bridge(wire);
  static const ServiceCommand commands[] = {{0, ServiceRead}, {1, ServiceWrite},
    {2, ServiceRead}, {3, ServiceRead}, {4, ServiceRead}, {5, ServiceRead}};
  static const ServiceDescriptor descriptor = {256, "org.example.sensor", 2, 3, commands, 6};
  assert(bridge.registerService(descriptor, handler, &calls));
  assert(bridge.reservePin(9) && bridge.isReserved(9));
  assert(bridge.setApplicationInfo("Test sketch", "0.1"));
  assert(!bridge.begin(9600) && !wire.active);
  assert(bridge.begin() && wire.active && !bridge.begin());
  assert(!bridge.setApplicationInfo("wrong", "1") && !bridge.enableGPIO(false));
  assert(!bridge.registerService(descriptor, handler));
  bridge.update();
  assert(wire.output.empty() && !mutations);

  stringValue(exchange(bridge, wire, 2, 0, 0, {0xa1, 0x61, 'd', 0x62, 'h', 'i'}), "r", "hi");
  Bytes response = exchange(bridge, wire, 0, 0, 6, empty);
  number(response, "buf_size", 128);
  number(response, "buf_count", 1);
  number(exchange(bridge, wire, 0, 10, 0, empty), "count", 5);
  response = exchange(bridge, wire, 0, 10, 1, empty);
  const Bytes groups = {0xbf, 0x66, 'g', 'r', 'o', 'u', 'p', 's', 0x85,
                        0, 10, 0x18, 64, 0x18, 65, 0x19, 1, 0, 0xff};
  assert(response == groups);
  number(exchange(bridge, wire, 0, 10, 2, empty), "group", 0);
  number(exchange(bridge, wire, 0, 10, 2, {0xa1, 0x65, 'i', 'n', 'd', 'e', 'x', 4}), "group", 256);
  response = exchange(bridge, wire, 0, 65, 0, empty);
  stringValue(response, "profile", "AVR_NANO");
  stringValue(response, "arch", "AVR");
  stringValue(response, "lib", "0.0.2");
  number(response, "rev", 1);
  response = exchange(bridge, wire, 0, 65, 1, empty);
  stringValue(response, "app", "Test sketch");
  stringValue(response, "appver", "0.1");
  response = exchange(bridge, wire, 0, 65, 2, {0xa1, 0x65, 'g', 'r', 'o', 'u', 'p', 0x19, 1, 0});
  stringValue(response, "name", "org.example.sensor");
  number(response, "major", 2);
  number(response, "minor", 3);
  number(exchange(bridge, wire, 0, 0, 6, empty, 0), "rc", 12);
  number(exchange(bridge, wire, 0, 0, 6, empty, 2), "rc", 13);
  number(exchange(bridge, wire, 0, 100, 0, empty), "rc", 8);
  number(exchange(bridge, wire, 0, 0, 6, {0xa0, 0}), "rc", 3);
  grouped(exchange(bridge, wire, 0, 64, 0, empty), 65, 1);
  grouped(exchange(bridge, wire, 0, 256, 0, withSid(0)), 65, 1);
  assert(!calls && !mutations);
  sid(exchange(bridge, wire, 2, 65, 3, withSid(0)));
  response = exchange(bridge, wire, 0, 64, 0, withSid(0));
  sid(response);
  number(response, "count", 22);
  response = exchange(bridge, wire, 0, 64, 1, withSid(1, {0x65, 'i', 'n', 'd', 'e', 'x', 21}));
  number(response, "pin", 21);
  stringValue(response, "label", "A7");
  number(response, "caps", 8);
  const Bytes pin3 = {0x63, 'p', 'i', 'n', 3};
  const Bytes pin9 = {0x63, 'p', 'i', 'n', 9};
  grouped(exchange(bridge, wire, 0, 64, 3, withSid(1, pin3)), 64, 6);
  grouped(exchange(bridge, wire, 0, 64, 3, withSid(1, pin9)), 64, 2);
  const Bytes mode3 = {0x63, 'p', 'i', 'n', 3, 0x64, 'm', 'o', 'd', 'e', 2};
  grouped(exchange(bridge, wire, 2, 64, 2, withSid(2, mode3, 8)), 65, 1);
  number(exchange(bridge, wire, 2, 64, 2, withSid(3, {0x63, 'p', 'i', 'n', 3,
    0x64, 'm', 'o', 'd', 'e', 2, 0x61, 'x', 0})), "rc", 3);
  assert(!mutations);
  sid(exchange(bridge, wire, 2, 64, 2, withSid(2, mode3)));
  assert(bridge.isClaimed(3) && modes[3] == OUTPUT);
  sid(exchange(bridge, wire, 2, 64, 4, withSid(2, {0x63, 'p', 'i', 'n', 3,
    0x65, 'v', 'a', 'l', 'u', 'e', 1})));
  assert(levels[3] == HIGH);
  number(exchange(bridge, wire, 0, 64, 3, withSid(1, pin3)), "value", 1);
  sid(exchange(bridge, wire, 2, 64, 6, withSid(2, {0x63, 'p', 'i', 'n', 3,
    0x64, 'd', 'u', 't', 'y', 0x18, 127})));
  assert(duties[3] == 127);
  const unsigned before = mutations;
  grouped(exchange(bridge, wire, 0, 64, 3, withSid(1, pin3)), 64, 7);
  assert(duties[3] == 127 && reads == 1 && mutations == before);
  number(exchange(bridge, wire, 0, 64, 5, withSid(1, {0x63, 'p', 'i', 'n', 21})), "value", 723);
  sid(exchange(bridge, wire, 2, 65, 3, withSid(0, {}, 8)), 8);
  assert(bridge.isClaimed(3) && duties[3] == 127);
  grouped(exchange(bridge, wire, 2, 64, 7, withSid(1, pin3)), 65, 1);
  sid(exchange(bridge, wire, 2, 64, 7, withSid(1, pin3, 8)), 8);
  assert(!bridge.isClaimed(3) && modes[3] == INPUT && levels[3] == LOW);
  response = exchange(bridge, wire, 0, 256, 0, withSid(0, {}, 8));
  sid(response, 8);
  CborMap result;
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
  assert(calls == 6);
  sid(exchange(bridge, wire, 2, 64, 2, withSid(2, mode3, 8)), 8);
  sid(exchange(bridge, wire, 2, 64, 8, withSid(0, {}, 8)), 8);
  assert(!bridge.isClaimed(3) && bridge.isReserved(9));
  sid(exchange(bridge, wire, 2, 64, 2, withSid(2, mode3, 8)), 8);
  bridge.end();
  assert(!wire.active && !bridge.isClaimed(3) && bridge.isReserved(9));
  assert(bridge.begin());
  grouped(exchange(bridge, wire, 0, 256, 0, withSid(0, {}, 8)), 65, 1);
  bridge.end();
  assert(bridge.enableGPIO(false) && bridge.begin());
  number(exchange(bridge, wire, 0, 10, 0, empty), "count", 4);
  number(exchange(bridge, wire, 0, 64, 0, empty), "rc", 8);
  bridge.end();
  printf("PASS: %u wire transactions and 10000 malformed-input trials\n", transactions);
}
