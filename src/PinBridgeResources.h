#pragma once

#include <stdint.h>

/** @brief Logical modes passed to configure callbacks (not Arduino pinMode constants). */
enum class ResourceMode : uint8_t {
  Input = 0,       /**< Input without pull-up. */
  InputPullUp = 1, /**< Input with pull-up. */
  Output = 2       /**< Output mode. */
};

/** @brief Bit mask of modes a configurable resource supports; combine with |. */
enum ResourceModeMask : uint8_t {
  ResourceModeInput = 1 << 0,       /**< Supports ResourceMode::Input. */
  ResourceModeInputPullUp = 1 << 1, /**< Supports ResourceMode::InputPullUp. */
  ResourceModeOutput = 1 << 2       /**< Supports ResourceMode::Output. */
};

/** @brief Result of a resource callback; failures become GPIO service errors. */
enum class ResourceStatus : uint8_t {
  Ok = 0,            /**< Operation completed successfully. */
  Unsupported = 3,   /**< Provider does not support this operation. */
  BadMode = 4,       /**< Requested mode is invalid or rejected. */
  BadValue = 5,      /**< Requested value is invalid for this resource. */
  NotConfigured = 6, /**< Provider requires prior configuration. */
  WrongMode = 7,     /**< Current provider mode is incompatible with the operation. */
  Failed = 8,        /**< Provider operation failed. */
  Busy = 9           /**< Provider is temporarily unable to perform the operation. */
};

/**
 * @brief Borrowed, immutable descriptor for a named digital or analogue signal.
 *
 * A null callback means the operation is unsupported. A resource can
 * represent a physical pin, a conditioned signal or a virtual value.
 * Each callback receives the context passed to registerResource() and
 * executes synchronously in PinBridge::update(), returning a ResourceStatus.
 * Keep the descriptor, name
 * and any context valid for the lifetime of registration.
 */
struct ResourceDescriptor {
  /**
   * @brief Case-sensitive name (1–24 ASCII characters) unique in the resource
   * registry. Start with an alphanumeric character; thereafter, alphanumeric,
   * underscore, hyphen and period are allowed. NUL-terminated and borrowed.
   */
  const char* name;

  /**
   * @brief Bitwise combination of ResourceModeMask values.
   * Zero for a fixed resource without a configure callback.
   */
  uint8_t modes;

  /**
   * @brief Apply a supported logical mode using the provider's own hardware API.
   *
   * initial selects the initial digital output level (false if omitted by
   * the host). Ignore initial for input modes. Return ResourceStatus::Ok
   * on success or an appropriate failure status.
   */
  ResourceStatus (*configure)(void* context, ResourceMode mode, bool initial);

  /**
   * @brief Read the current digital logic value into value.
   * Assign value before returning Ok. The provider defines how it is obtained.
   */
  ResourceStatus (*read)(void* context, bool& value);

  /** @brief Apply a requested digital logic value (false = low, true = high). */
  ResourceStatus (*write)(void* context, bool value);

  /**
   * @brief Read a normalized analogue input value (0–1023).
   * Assign value before returning Ok; values outside this range are rejected.
   */
  ResourceStatus (*analog)(void* context, uint16_t& value);

  /**
   * @brief Apply a normalized analogue output value (0–255).
   *
   * The historical field name and duty parameter do not require PWM hardware.
   * The provider chooses scaling, output technology and timing.
   */
  ResourceStatus (*pwm)(void* context, uint8_t duty);

  /**
   * @brief Perform the provider's explicit release operation.
   *
   * The sketch defines the resulting hardware or application state.
   * Not called automatically by disconnect, session changes or end().
   */
  ResourceStatus (*release)(void* context);
};

/**
 * @brief Optional C++11 constexpr helper for building a ResourceDescriptor.
 *
 * Select callbacks by name rather than by aggregate field order. Each
 * setter returns a new builder and leaves the original unchanged. Passing
 * nullptr clears that callback (with a zero mask for configure).
 * Unspecified callbacks are null. No hardware is accessed and no
 * dynamic allocation is performed. Store the completed descriptor in
 * sufficiently long-lived storage before registering it.
 */
class ResourceBuilder {
public:
  /**
   * @brief Start a named resource with no supported operations.
   * @param name Borrowed, NUL-terminated resource name (see ResourceDescriptor).
   */
  explicit constexpr ResourceBuilder(const char* name)
    : descriptor_{name, 0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr} {}

  /**
   * @brief Set the supported mode mask and configuration callback.
   * @param modes Combination of ResourceModeMask bits; zero without a callback.
   * @param callback Provider function applying the mode and initial output level.
   * @return A new builder with the mode and configuration fields replaced.
   */
  constexpr ResourceBuilder configure(uint8_t modes,
      decltype(ResourceDescriptor::configure) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, modes, callback, descriptor_.read,
      descriptor_.write, descriptor_.analog, descriptor_.pwm, descriptor_.release
    });
  }

  /**
   * @brief Set the digital read callback.
   * @param callback Provider function assigning its Boolean output reference.
   * @return A new builder with the read callback replaced.
   */
  constexpr ResourceBuilder read(decltype(ResourceDescriptor::read) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, callback,
      descriptor_.write, descriptor_.analog, descriptor_.pwm, descriptor_.release
    });
  }

  /**
   * @brief Set the digital write callback.
   * @param callback Provider function applying a Boolean logic value.
   * @return A new builder with the write callback replaced.
   */
  constexpr ResourceBuilder write(decltype(ResourceDescriptor::write) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, descriptor_.read,
      callback, descriptor_.analog, descriptor_.pwm, descriptor_.release
    });
  }

  /**
   * @brief Set the analogue-input callback (ResourceDescriptor::analog).
   * @param callback Provider function assigning its output reference to a value of 0–1023.
   * @return A new builder with the analogue-input callback replaced.
   */
  constexpr ResourceBuilder analogRead(decltype(ResourceDescriptor::analog) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, descriptor_.read,
      descriptor_.write, callback, descriptor_.pwm, descriptor_.release
    });
  }

  /**
   * @brief Set the analogue-output callback (ResourceDescriptor::pwm).
   * @param callback Provider function applying a normalized value of 0–255.
   * @return A new builder with the analogue-output callback replaced.
   *
   * The provider may implement PWM, DAC output or a virtual signal.
   */
  constexpr ResourceBuilder analogWrite(decltype(ResourceDescriptor::pwm) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, descriptor_.read,
      descriptor_.write, descriptor_.analog, callback, descriptor_.release
    });
  }

  /**
   * @brief Set the explicit release callback.
   * @param callback Provider function defining what release means for the resource.
   * @return A new builder with the release callback replaced.
   */
  constexpr ResourceBuilder release(decltype(ResourceDescriptor::release) callback) const {
    return ResourceBuilder(ResourceDescriptor{
      descriptor_.name, descriptor_.modes, descriptor_.configure, descriptor_.read,
      descriptor_.write, descriptor_.analog, descriptor_.pwm, callback
    });
  }

  /**
   * @brief Return the completed ResourceDescriptor by value.
   * @return Descriptor to store before registering the resource.
   *
   * @warning Do not pass build() directly to registerResource(). PinBridge
   * borrows the descriptor, so a temporary would leave a dangling pointer.
   * Registration validates the descriptor and its supported modes.
   */
  constexpr ResourceDescriptor build() const {
    return descriptor_;
  }

private:
  explicit constexpr ResourceBuilder(ResourceDescriptor descriptor)
    : descriptor_(descriptor) {}

  ResourceDescriptor descriptor_;
};
