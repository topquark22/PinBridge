#include "ArduinoSerialTransport.h"

#ifndef PINBRIDGE_NO_DEFAULT_TRANSPORT
#include <Arduino.h>

namespace pinbridge {
namespace detail {

bool ArduinoSerialTransport::begin(unsigned long baud) {
  if (baud != 115200) return false;
  Serial.begin(baud); // UART cores default to 8N1; native USB may ignore baud.
#if defined(ARDUINO_ARCH_ESP8266)
  // UART0 carries only SMP frames, not ESP8266 core debug messages.
  Serial.setDebugOutput(false);
#endif
  return true;
}

void ArduinoSerialTransport::end() {
  Serial.end();
}

int ArduinoSerialTransport::readByte() {
  return Serial.read();
}

bool ArduinoSerialTransport::writeByte(uint8_t byte) {
  if (Serial.availableForWrite() <= 0) return false;
  return Serial.write(byte) == 1;
}

} // namespace detail
} // namespace pinbridge

#endif
