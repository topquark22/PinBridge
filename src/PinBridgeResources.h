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
