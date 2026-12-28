#pragma once

#include <stdint.h>

enum class ResourceMode : uint8_t {
  Input = 0,
  InputPullUp = 1,
  Output = 2
};

enum ResourceModeMask : uint8_t {
  ResourceModeInput = 1 << 0,
  ResourceModeInputPullUp = 1 << 1,
  ResourceModeOutput = 1 << 2
};

enum class ResourceStatus : uint8_t {
  Ok = 0,
  Unsupported = 3,
  BadMode = 4,
  BadValue = 5,
  NotConfigured = 6,
  WrongMode = 7,
  Failed = 8,
  Busy = 9
};

// Borrowed immutable descriptor; a null callback means unsupported.
struct ResourceDescriptor {
  const char* name;
  uint8_t modes;
  ResourceStatus (*configure)(void* context, ResourceMode mode, bool initial);
  ResourceStatus (*read)(void* context, bool& value);
  ResourceStatus (*write)(void* context, bool value);
  ResourceStatus (*analog)(void* context, uint16_t& value);
  ResourceStatus (*pwm)(void* context, uint8_t duty);
  ResourceStatus (*release)(void* context);
};

// Optional C++11 constexpr helper; builds the existing aggregate by value.
// Each operation returns a new builder, leaving the original unchanged.
class ResourceBuilder {
public:
  explicit constexpr ResourceBuilder(const char* name)
    : descriptor_{name, 0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr} {}

  constexpr ResourceBuilder configure(uint8_t modes,
      decltype(ResourceDescriptor::configure) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, modes, callback, descriptor_.read,
      descriptor_.write, descriptor_.analog, descriptor_.pwm, descriptor_.release
    });
  }

  constexpr ResourceBuilder read(decltype(ResourceDescriptor::read) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, callback,
      descriptor_.write, descriptor_.analog, descriptor_.pwm, descriptor_.release
    });
  }

  constexpr ResourceBuilder write(decltype(ResourceDescriptor::write) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, descriptor_.read,
      callback, descriptor_.analog, descriptor_.pwm, descriptor_.release
    });
  }

  constexpr ResourceBuilder analogRead(decltype(ResourceDescriptor::analog) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, descriptor_.read,
      descriptor_.write, callback, descriptor_.pwm, descriptor_.release
    });
  }

  constexpr ResourceBuilder analogWrite(decltype(ResourceDescriptor::pwm) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, descriptor_.read,
      descriptor_.write, descriptor_.analog, callback, descriptor_.release
    });
  }

  // Deprecated aliases; the underlying descriptor and wire names stay unchanged.
#if __cplusplus >= 201402L
  [[deprecated("Use analogRead() instead")]]
#elif defined(__GNUC__) || defined(__clang__)
  __attribute__((deprecated("Use analogRead() instead")))
#endif
  constexpr ResourceBuilder analog(decltype(ResourceDescriptor::analog) callback) const {
    return analogRead(callback);
  }

#if __cplusplus >= 201402L
  [[deprecated("Use analogWrite() instead")]]
#elif defined(__GNUC__) || defined(__clang__)
  __attribute__((deprecated("Use analogWrite() instead")))
#endif
  constexpr ResourceBuilder pwm(decltype(ResourceDescriptor::pwm) callback) const {
    return analogWrite(callback);
  }

  constexpr ResourceBuilder release(decltype(ResourceDescriptor::release) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, descriptor_.read,
      descriptor_.write, descriptor_.analog, descriptor_.pwm, callback
    });
  }

  constexpr ResourceDescriptor build() const {
    return descriptor_;
  }

private:
  explicit constexpr ResourceBuilder(ResourceDescriptor descriptor)
    : descriptor_(descriptor) {}

  ResourceDescriptor descriptor_;
};
