// Compile and optionally upload on the classic ATmega328P Nano.
// This is a local smoke test, not the PinBridge protocol server.
#include <PinBridgeTransport.h>
#include <detail/NanoBackend.h>
#include <detail/SmpSerial.h>

using namespace pinbridge::detail;

NanoBackend backend;
NanoSerialTransport transport;
GpioController gpio(backend, transport);
uint8_t receiveBuffer[SmpPacketCapacity];
SmpSerialReceiver receiver(receiveBuffer, sizeof(receiveBuffer));
SmpSerialTransmitter transmitter;

void setup() {
  Serial.begin(115200);
  uint16_t crc = 0;
  const char* text = "123456789";
  while (*text) {
    crc = smpCrcUpdate(crc, uint8_t(*text++));
  }

  PinDescriptor pin;
  bool reserved;
  bool ok = crc == 0x31c3 && gpio.validProfile() && gpio.count() == 22
      && gpio.info(21, pin, reserved) && pin.logical == 21
      && pin.native == A7 && pin.caps == AnalogInput && !reserved
      && gpio.isReserved(0) && gpio.isReserved(1)
      && gpio.reservePin(13) && gpio.isReserved(13)
      && gpio.unreservePin(13) && !gpio.isReserved(13);

  receiver.reset();
  transmitter.reset();
  Serial.println(ok ? F("PinBridge foundation: PASS") : F("PinBridge foundation: FAIL"));
}

void loop() {}
