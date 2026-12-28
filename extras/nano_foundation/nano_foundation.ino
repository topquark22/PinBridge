// Compile and optionally upload on the classic ATmega328P Nano.
// This is a local smoke test, not the PinBridge protocol server.
#include <PinBridgeTransport.h>
#include <detail/NamedRegistry.h>
#include <detail/SmpSerial.h>

using namespace pinbridge::detail;

ResourceRegistry resources;
MethodRegistry methods;
uint8_t receiveBuffer[SmpPacketCapacity];
SmpSerialReceiver receiver(receiveBuffer, sizeof(receiveBuffer));
SmpSerialTransmitter transmitter;
unsigned calls = 0;

ResourceStatus readValue(void*, bool& value) {
  ++calls;
  value = true;
  return ResourceStatus::Ok;
}

ServiceStatus method(const ServiceRequest&, ServiceReply&, void*) {
  ++calls;
  return ServiceStatus::ok();
}

static const ResourceDescriptor resource = {
  "button", 0, nullptr, readValue, nullptr, nullptr, nullptr, nullptr
};
static const MethodDescriptor operation = {"status", ServiceRead};

void setup() {
  Serial.begin(115200);
  uint16_t crc = 0;
  const char* text = "123456789";
  while (*text) {
    crc = smpCrcUpdate(crc, uint8_t(*text++));
  }

  bool ok = crc == 0x31c3 && resources.add(resource, nullptr)
      && resources.count() == 1 && resources.find("button", 6) == resources.at(0)
      && ResourceRegistry::capabilities(resource) == 1
      && !resources.add(resource, nullptr) && !resources.find("missing", 7)
      && methods.add(operation, method, nullptr)
      && methods.find("status", 6) == methods.at(0)
      && !methods.add(operation, method, nullptr) && !calls;

  receiver.reset();
  transmitter.reset();
  Serial.println(ok ? F("PinBridge foundation: PASS") : F("PinBridge foundation: FAIL"));
}

void loop() {}
