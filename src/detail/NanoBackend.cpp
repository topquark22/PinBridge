#include "NanoBackend.h"

#if !defined(ARDUINO_AVR_NANO) || !defined(__AVR_ATmega328P__)
#error "PinBridge's initial backend requires the classic ATmega328P Nano (ARDUINO_AVR_NANO)"
#endif

#include <Arduino.h>

namespace pinbridge {
namespace detail {

bool NanoBackend::descriptor(uint8_t index, PinDescriptor& result) const {
  if (index >= count()) return false;
  result = {};
  result.logical = index;
  result.native = index;
  result.permanent = index < 2;
  if (index < 14) {
    result.label[0] = 'D';
    if (index < 10) {
      result.label[1] = '0' + index;
    } else {
      result.label[1] = '1';
      result.label[2] = '0' + index - 10;
    }
  } else {
    result.label[0] = 'A';
    result.label[1] = '0' + index - 14;
    // The classic Nano variant provides A0..A7 as distinct native IDs.
    switch (index) {
      case 14: result.native = A0; break;
      case 15: result.native = A1; break;
      case 16: result.native = A2; break;
      case 17: result.native = A3; break;
      case 18: result.native = A4; break;
      case 19: result.native = A5; break;
      case 20: result.native = A6; break;
      case 21: result.native = A7; break;
    }
  }
  if (result.permanent) return true;
  if (index < 20) result.caps = DigitalInput | DigitalOutput | PullUp;
  if (index >= 14) result.caps |= AnalogInput;
  if (index == 3 || index == 5 || index == 6
      || index == 9 || index == 10 || index == 11) result.caps |= HardwarePwm;
  return true;
}

void NanoBackend::configure(uint8_t pin, GpioMode mode, uint8_t initial) {
  if (mode == GpioMode::Output) {
    // digitalWrite also disconnects any PWM on the classic AVR core.
    digitalWrite(pin, initial ? HIGH : LOW);
    pinMode(pin, OUTPUT);
  } else {
    // Stop driving before changing the latch and disconnecting PWM.
    pinMode(pin, INPUT);
    digitalWrite(pin, mode == GpioMode::InputPullUp ? HIGH : LOW);
  }
}

uint8_t NanoBackend::read(uint8_t pin) {
  return digitalRead(pin) == HIGH ? 1 : 0;
}

void NanoBackend::write(uint8_t pin, uint8_t value) {
  digitalWrite(pin, value ? HIGH : LOW);
}

uint16_t NanoBackend::analog(uint8_t pin) {
  return uint16_t(analogRead(pin));
}

void NanoBackend::pwm(uint8_t pin, uint8_t duty) {
  if (duty == 0 || duty == 255) {
    digitalWrite(pin, duty == 255 ? HIGH : LOW);
  } else {
    analogWrite(pin, duty);
  }
}

void NanoBackend::release(uint8_t pin) {
  pinMode(pin, INPUT);
  digitalWrite(pin, LOW);
}

bool NanoSerialTransport::begin(unsigned long baud) {
  if (baud != 115200) return false;
  Serial.begin(baud, SERIAL_8N1);
  return true;
}

void NanoSerialTransport::end() {
  Serial.end();
}

int NanoSerialTransport::readByte() {
  return Serial.read();
}

bool NanoSerialTransport::writeByte(uint8_t byte) {
  if (Serial.availableForWrite() <= 0) return false;
  return Serial.write(byte) == 1;
}

} // namespace detail
} // namespace pinbridge
