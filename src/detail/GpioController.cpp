#include "GpioController.h"

#include <string.h>

namespace pinbridge {
namespace detail {

GpioController::GpioController(GpioBackend& backend, const PinBridgeTransport& transport)
    : backend_(backend), transport_(transport), states_{} {}

uint8_t GpioController::count() const {
  const uint8_t n = backend_.count();
  return n <= MaxPins ? n : 0;
}

bool GpioController::validProfile() const {
  if (!count() || !backend_.revision()) return false;
  PinDescriptor pin, other;
  for (uint8_t i = 0; i < count(); ++i) {
    if (!backend_.descriptor(i, pin) || !pin.label[0]
        || !memchr(pin.label, 0, sizeof(pin.label))
        || (pin.caps & ~uint16_t(31))
        || ((pin.caps & PullUp) && !(pin.caps & DigitalInput))
        || ((pin.caps & HardwarePwm) && !(pin.caps & DigitalOutput))) return false;
    for (uint8_t j = 0; j < i; ++j) {
      if (!backend_.descriptor(j, other) || pin.logical == other.logical
          || pin.native == other.native) return false;
    }
  }
  return true;
}

int GpioController::find(uint16_t identifier, bool native, PinDescriptor& pin) const {
  for (uint8_t i = 0; i < count(); ++i) {
    if (backend_.descriptor(i, pin)
        && (native ? pin.native : pin.logical) == identifier) return i;
  }
  return -1;
}

bool GpioController::permanent(const PinDescriptor& pin) const {
  return pin.permanent || transport_.reservesPin(pin.native);
}

bool GpioController::reserved(uint8_t index, const PinDescriptor& pin) const {
  return permanent(pin) || states_[index] == Reserved;
}

bool GpioController::claimed(uint8_t index) const {
  return states_[index] >= Input;
}

bool GpioController::info(uint16_t index, PinDescriptor& pin, bool& isReserved) const {
  if (index >= count() || !backend_.descriptor(uint8_t(index), pin)) return false;
  isReserved = reserved(uint8_t(index), pin);
  return true;
}

bool GpioController::reservePin(uint8_t native) {
  PinDescriptor pin;
  const int index = find(native, true, pin);
  if (index < 0 || claimed(uint8_t(index))) return false;
  if (!permanent(pin)) states_[index] = Reserved;
  return true;
}

bool GpioController::unreservePin(uint8_t native) {
  PinDescriptor pin;
  const int index = find(native, true, pin);
  if (index < 0 || permanent(pin) || claimed(uint8_t(index))) return false;
  states_[index] = Free;
  return true;
}

bool GpioController::isReserved(uint8_t native) const {
  PinDescriptor pin;
  const int index = find(native, true, pin);
  return index >= 0 && reserved(uint8_t(index), pin);
}

bool GpioController::isClaimed(uint8_t native) const {
  PinDescriptor pin;
  const int index = find(native, true, pin);
  return index >= 0 && claimed(uint8_t(index)) && !reserved(uint8_t(index), pin);
}

void GpioController::releaseAt(uint8_t index, const PinDescriptor& pin) {
  if (claimed(index) && !reserved(index, pin)) {
    backend_.release(pin.native);
    states_[index] = Free;
  }
}

bool GpioController::releasePin(uint8_t native) {
  PinDescriptor pin;
  const int index = find(native, true, pin);
  if (index < 0 || reserved(uint8_t(index), pin)
      || !(pin.caps & (DigitalInput | DigitalOutput))) return false;
  releaseAt(uint8_t(index), pin);
  return true;
}

void GpioController::releaseAll() {
  PinDescriptor pin;
  for (uint8_t i = 0; i < count(); ++i) {
    if (backend_.descriptor(i, pin)) releaseAt(i, pin);
  }
}

GpioError GpioController::available(uint16_t logical, PinDescriptor& pin,
                                   uint8_t& index) const {
  const int found = find(logical, false, pin);
  if (found < 0) return GpioError::BadPin;
  index = uint8_t(found);
  return reserved(index, pin) ? GpioError::ReservedPin : GpioError::Ok;
}

GpioError GpioController::mode(uint16_t logical, uint16_t modeValue,
                              bool hasValue, uint16_t value) {
  PinDescriptor pin;
  uint8_t index;
  GpioError error = available(logical, pin, index);
  if (error != GpioError::Ok) return error;
  if (modeValue > 2) return GpioError::BadMode;
  if (hasValue && (modeValue != 2 || value > 1)) return GpioError::BadValue;
  const uint16_t required = modeValue == 2 ? DigitalOutput
      : modeValue == 1 ? DigitalInput | PullUp : DigitalInput;
  if ((pin.caps & required) != required) return GpioError::Unsupported;
  backend_.configure(pin.native, GpioMode(modeValue), hasValue ? uint8_t(value) : 0);
  states_[index] = modeValue == 2 ? Output : modeValue == 1 ? InputPullUp : Input;
  return GpioError::Ok;
}

GpioError GpioController::read(uint16_t logical, uint8_t& value) {
  PinDescriptor pin;
  uint8_t index;
  GpioError error = available(logical, pin, index);
  if (error != GpioError::Ok) return error;
  if (!(pin.caps & DigitalInput)) return GpioError::Unsupported;
  if (!claimed(index)) return GpioError::NotConfigured;
  if (states_[index] == Pwm) return GpioError::WrongMode;
  value = backend_.read(pin.native) ? 1 : 0;
  return GpioError::Ok;
}

GpioError GpioController::write(uint16_t logical, uint16_t value) {
  PinDescriptor pin;
  uint8_t index;
  GpioError error = available(logical, pin, index);
  if (error != GpioError::Ok) return error;
  if (value > 1) return GpioError::BadValue;
  if (!(pin.caps & DigitalOutput)) return GpioError::Unsupported;
  if (!claimed(index)) return GpioError::NotConfigured;
  if (states_[index] != Output && states_[index] != Pwm) return GpioError::WrongMode;
  backend_.write(pin.native, uint8_t(value));
  states_[index] = Output;
  return GpioError::Ok;
}

GpioError GpioController::analog(uint16_t logical, uint16_t& value) {
  PinDescriptor pin;
  uint8_t index;
  GpioError error = available(logical, pin, index);
  if (error != GpioError::Ok) return error;
  if (!(pin.caps & AnalogInput)) return GpioError::Unsupported;
  if (pin.caps & (DigitalInput | DigitalOutput)) {
    if (!claimed(index)) return GpioError::NotConfigured;
    if (states_[index] != Input && states_[index] != InputPullUp) {
      return GpioError::WrongMode;
    }
  }
  value = backend_.analog(pin.native);
  return GpioError::Ok;
}

GpioError GpioController::pwm(uint16_t logical, uint16_t duty) {
  PinDescriptor pin;
  uint8_t index;
  GpioError error = available(logical, pin, index);
  if (error != GpioError::Ok) return error;
  if (duty > 255) return GpioError::BadValue;
  if (!(pin.caps & HardwarePwm) || !(pin.caps & DigitalOutput)) return GpioError::Unsupported;
  if (!claimed(index)) return GpioError::NotConfigured;
  if (states_[index] != Output && states_[index] != Pwm) return GpioError::WrongMode;
  backend_.pwm(pin.native, uint8_t(duty));
  states_[index] = duty == 0 || duty == 255 ? Output : Pwm;
  return GpioError::Ok;
}

GpioError GpioController::release(uint16_t logical) {
  PinDescriptor pin;
  uint8_t index;
  GpioError error = available(logical, pin, index);
  if (error != GpioError::Ok) return error;
  if (!(pin.caps & (DigitalInput | DigitalOutput))) return GpioError::Unsupported;
  releaseAt(index, pin);
  return GpioError::Ok;
}

} // namespace detail
} // namespace pinbridge
