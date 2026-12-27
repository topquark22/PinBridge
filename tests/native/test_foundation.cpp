#include "detail/SmpSerial.h"
#include "detail/SmpDispatcher.h"
#include "detail/NanoBackend.h"
#include <Arduino.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "vectors.h"

using namespace pinbridge::detail;

HardwareSerial Serial;
static uint8_t modes[22], levels[22], duties[22];
static unsigned mutations, reads;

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
  // AVR digitalRead disconnects active PWM. Detect an accidental call.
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
  bool reservesPin(uint8_t pin) const override { return pin == 4; }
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
  const CommandRoute route = dispatcher.route(header, true);
  assert(route.kind == RouteKind::Application && route.service == registry.at(0));
  header.operation = 2;
  assert(dispatcher.route(header, true).kind == RouteKind::Unsupported);
  header.group = 64;
  header.command = 2;
  assert(dispatcher.route(header, true).kind == RouteKind::Gpio);
  assert(dispatcher.route(header, false).kind == RouteKind::Unsupported);
  header.group = 0;
  header.command = 5; // OS reset is never exposed.
  assert(dispatcher.route(header, true).kind == RouteKind::Unsupported);
  uint16_t group;
  assert(dispatcher.groupCount(true) == 8 && dispatcher.groupCount(false) == 7);
  assert(dispatcher.groupAt(2, true, group) && group == 64);
  assert(dispatcher.groupAt(2, false, group) && group == 65);
  assert(dispatcher.groupAt(3, false, group) && group == 256);
  assert(!dispatcher.groupAt(65535, true, group));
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

static void testGpio() {
  NanoBackend backend;
  Capture transport;
  GpioController gpio(backend, transport);
  assert(gpio.validProfile() && gpio.count() == 22);
  assert(mutations == 0);
  PinDescriptor pin;
  bool reserved = false;
  for (uint8_t i = 0; i < 22; ++i) {
    assert(gpio.info(i, pin, reserved) && pin.logical == i && pin.native == i);
    assert(reserved == (i == 0 || i == 1 || i == 4));
  }
  assert(strcmp(pin.label, "A7") == 0 && pin.caps == AnalogInput);
  assert(!gpio.info(65535, pin, reserved));
  assert(gpio.reservePin(0) && !gpio.unreservePin(0));
  assert(gpio.reservePin(13) && gpio.isReserved(13));
  assert(gpio.reservePin(A7));
  assert(!gpio.reservePin(100));
  assert(gpio.mode(0, 2, false, 0) == GpioError::ReservedPin);
  assert(gpio.mode(4, 2, false, 0) == GpioError::ReservedPin);
  assert(gpio.mode(13, 2, false, 0) == GpioError::ReservedPin);
  assert(gpio.mode(20, 2, false, 0) == GpioError::Unsupported);
  assert(gpio.mode(2, 3, false, 0) == GpioError::BadMode);
  assert(gpio.mode(2, 1, true, 1) == GpioError::BadValue);
  assert(gpio.write(2, 3) == GpioError::BadValue);
  assert(gpio.write(2, 1) == GpioError::NotConfigured);
  assert(mutations == 0);
  assert(gpio.mode(2, 2, true, 1) == GpioError::Ok);
  assert(modes[2] == OUTPUT && levels[2] == HIGH && gpio.isClaimed(2));
  assert(!gpio.reservePin(2));
  assert(gpio.mode(3, 2, false, 0) == GpioError::Ok);
  assert(gpio.pwm(3, 128) == GpioError::Ok && duties[3] == 128);
  uint8_t value = 77;
  assert(gpio.read(3, value) == GpioError::WrongMode && value == 77);
  assert(duties[3] == 128 && reads == 0);
  assert(gpio.pwm(3, 256) == GpioError::BadValue && duties[3] == 128);
  assert(gpio.pwm(2, 0) == GpioError::Unsupported);
  assert(gpio.write(3, 1) == GpioError::Ok && duties[3] == 0);
  assert(gpio.read(3, value) == GpioError::Ok && value == 1);
  assert(gpio.pwm(3, 255) == GpioError::Ok && gpio.read(3, value) == GpioError::Ok);
  assert(gpio.mode(3, 1, false, 0) == GpioError::Ok && modes[3] == INPUT && levels[3] == HIGH);
  assert(gpio.write(3, 1) == GpioError::WrongMode);
  uint16_t adc = 0;
  assert(gpio.analog(21, adc) == GpioError::ReservedPin);
  assert(gpio.unreservePin(A7) && gpio.analog(21, adc) == GpioError::Ok && adc == 723);
  assert(gpio.analog(14, adc) == GpioError::NotConfigured);
  assert(gpio.mode(14, 0, false, 0) == GpioError::Ok);
  assert(gpio.analog(14, adc) == GpioError::Ok && adc == 723);
  levels[13] = HIGH;
  modes[13] = OUTPUT;
  levels[7] = HIGH;
  modes[7] = OUTPUT;
  const unsigned before = mutations;
  assert(gpio.release(7) == GpioError::Ok && mutations == before);
  assert(gpio.release(2) == GpioError::Ok && !gpio.isClaimed(2));
  assert(modes[2] == INPUT && levels[2] == LOW);
  gpio.releaseAll();
  assert(modes[13] == OUTPUT && levels[13] == HIGH && gpio.isReserved(13));
  assert(modes[7] == OUTPUT && levels[7] == HIGH);
  assert(modes[3] == INPUT && levels[3] == LOW && !gpio.isClaimed(3));
  assert(!gpio.isClaimed(A0));
  assert(!gpio.releasePin(A7));
  assert(!gpio.releasePin(13));
}

int main() {
  testFraming();
  testHeader();
  testServices();
  testGpio();
  NanoSerialTransport serial;
  assert(!serial.begin(9600));
  assert(serial.begin(115200) && Serial.baud == 115200);
  assert(!serial.writeByte(42));
  Serial.capacity = 1;
  assert(serial.writeByte(42) && Serial.last == 42);
  serial.end();
  assert(!Serial.baud);
  puts("PinBridge foundation tests passed (121 independent SMP packet vectors, registry, GPIO and backpressure).");
}
