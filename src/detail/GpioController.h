#pragma once

#include "../PinBridgeTransport.h"

namespace pinbridge {
namespace detail {

enum : uint16_t {
  DigitalInput = 1, DigitalOutput = 2, PullUp = 4,
  AnalogInput = 8, HardwarePwm = 16
};

enum class GpioError : uint8_t {
  Ok = 0, BadPin = 1, ReservedPin = 2, Unsupported = 3,
  BadMode = 4, BadValue = 5, NotConfigured = 6, WrongMode = 7
};

enum class GpioMode : uint8_t { Input = 0, InputPullUp = 1, Output = 2 };

struct PinDescriptor {
  uint16_t logical;
  uint8_t native;
  uint16_t caps;
  bool permanent;
  char label[17];
};

// Backend methods are called only after common validation. Capabilities must
// describe operations the backend can safely provide for the selected board.
class GpioBackend {
public:
  virtual ~GpioBackend() {}
  virtual const char* profile() const = 0;
  virtual const char* architecture() const = 0;
  virtual uint16_t revision() const = 0;
  virtual uint8_t count() const = 0;
  virtual bool descriptor(uint8_t index, PinDescriptor& result) const = 0;
  virtual void configure(uint8_t pin, GpioMode mode, uint8_t initial) = 0;
  virtual uint8_t read(uint8_t pin) = 0;
  virtual void write(uint8_t pin, uint8_t value) = 0;
  virtual uint16_t analog(uint8_t pin) = 0;
  virtual void pwm(uint8_t pin, uint8_t duty) = 0;
  virtual void release(uint8_t pin) = 0;
};

// GPIO ownership and validation, independent of serial, SMP and CBOR.
class GpioController {
public:
  static constexpr uint8_t MaxPins = 22;

  GpioController(GpioBackend& backend, const PinBridgeTransport& transport);
  bool validProfile() const;
  uint8_t count() const;
  bool info(uint16_t index, PinDescriptor& pin, bool& reserved) const;

  bool reservePin(uint8_t native);
  bool unreservePin(uint8_t native);
  bool isReserved(uint8_t native) const;
  bool isClaimed(uint8_t native) const;
  bool releasePin(uint8_t native);
  void releaseAll();

  GpioError mode(uint16_t logical, uint16_t mode, bool hasValue, uint16_t value);
  GpioError read(uint16_t logical, uint8_t& value);
  GpioError write(uint16_t logical, uint16_t value);
  GpioError analog(uint16_t logical, uint16_t& value);
  GpioError pwm(uint16_t logical, uint16_t duty);
  GpioError release(uint16_t logical);

private:
  enum State : uint8_t { Free, Reserved, Input, InputPullUp, Output, Pwm };
  GpioBackend& backend_;
  const PinBridgeTransport& transport_;
  uint8_t states_[MaxPins];
  int find(uint16_t identifier, bool native, PinDescriptor& pin) const;
  bool permanent(const PinDescriptor& pin) const;
  bool reserved(uint8_t index, const PinDescriptor& pin) const;
  bool claimed(uint8_t index) const;
  GpioError available(uint16_t logical, PinDescriptor& pin, uint8_t& index) const;
  void releaseAt(uint8_t index, const PinDescriptor& pin);
};

} // namespace detail
} // namespace pinbridge
