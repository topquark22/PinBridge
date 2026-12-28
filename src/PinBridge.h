#pragma once

#include <Arduino.h>
#include "PinBridgeServices.h"
#include "PinBridgeTransport.h"
#include "PinBridgeResources.h"
#include "detail/NamedRegistry.h"
#include "detail/SmpDispatcher.h"
#include "detail/SmpSerial.h"

namespace pinbridge {
namespace detail {
class CborMap;
class CborWriter;
}
}

/**
 * @brief Cooperative SMP server for sketch-defined resources and services.
 *
 * Register callbacks before begin(), then call update() from loop().
 * The sketch retains ownership of hardware and application state.
 * PinBridge borrows descriptors, strings, contexts and custom transports;
 * it does not copy or delete them. Instances cannot be copied.
 */
class PinBridge {
public:
#ifndef PINBRIDGE_NO_DEFAULT_TRANSPORT
  /**
   * @brief Construct a controller using the default Arduino Serial transport.
   *
   * Does not open the port or configure any pins. Use only one owner of
   * the serial port; do not mix ordinary Serial output with PinBridge.
   */
  PinBridge();
#endif
  /**
   * @brief Construct a controller using a caller-supplied byte transport.
   * @param transport Transport that must outlive this PinBridge instance.
   *
   * Does not start or take ownership of the transport.
   */
  explicit PinBridge(PinBridgeTransport& transport);

  /**
   * @brief Start the transport and establish a fresh protocol state.
   * @param baud Serial baud rate; currently only 115200 is accepted.
   * @return true on success; false if already active, the application
   * identity or baud rate is invalid, or the transport cannot start.
   *
   * Retains existing registrations and does not wait for a host.
   */
  bool begin(unsigned long baud = 115200);

  /**
   * @brief Service pending protocol I/O and at most one complete request.
   *
   * Call regularly from loop(). Callbacks run synchronously inside this
   * function and should return promptly. Inactive or nested calls are ignored.
   */
  void update();

  /**
   * @brief Stop the transport and clear the protocol/session state.
   *
   * Retains registrations; does not release or alter resources. A later
   * begin() can reuse them. Ignored while inactive or inside update().
   */
  void end();

  /**
   * @brief Set the sketch's discoverable application identity.
   * @param name NUL-terminated UTF-8 application name (1–24 bytes).
   * @param version NUL-terminated UTF-8 application version (1–24 bytes).
   * @return true if accepted; false while active or if either string is invalid.
   *
   * Call before begin(). Both strings are borrowed and must remain valid
   * and unchanged while in use. Version the sketch's interface independently
   * of the PinBridge library and protocol versions. If not set, the identity
   * defaults to PinBridge and the current library version.
   */
  bool setApplicationInfo(const char* name, const char* version);
  /**
   * @brief Expose a named digital or analogue signal via registered callbacks.
   * @param descriptor Long-lived, immutable resource descriptor.
   * @param context Optional sketch-owned object passed to each callback.
   * @return true if registered; false if active, invalid, duplicate, or full.
   *
   * Register before begin(). The descriptor is borrowed, not copied:
   * never pass a temporary (including a direct ResourceBuilder::build()
   * expression). Its name and context must also remain valid for the
   * lifetime of the registration. No callback is invoked by registration.
   */
  bool registerResource(const ResourceDescriptor& descriptor, void* context = nullptr);
  /**
   * @brief Expose a named application operation for remote procedure calls.
   * @param descriptor Long-lived method descriptor with one read/write operation.
   * @param handler Non-null callback receiving typed arguments and building a reply.
   * @param context Optional sketch-owned object passed to the handler.
   * @return true if registered; false if active, invalid, duplicate, or full.
   *
   * Register before begin(); the descriptor, its name and context must
   * remain valid for the lifetime of registration.
   */
  bool registerMethod(const MethodDescriptor& descriptor,
                      ServiceHandler handler, void* context = nullptr);
  /**
   * @brief Register an application-defined SMP service and command handler.
   * @param descriptor Long-lived contract descriptor, including its command table.
   * @param handler Non-null callback for all declared commands in this group.
   * @param context Optional sketch-owned object passed to the handler.
   * @return true if registered; false if active, invalid, duplicate, or full.
   *
   * Register before begin(). The descriptor, name, command table and
   * context must remain valid for the lifetime of registration.
   */
  bool registerService(const ServiceDescriptor& descriptor,
                       ServiceHandler handler, void* context = nullptr);

  PinBridge(const PinBridge&) = delete;
  PinBridge& operator=(const PinBridge&) = delete;

private:
  PinBridgeTransport& transport_;
  pinbridge::detail::ResourceRegistry resources_;
  pinbridge::detail::MethodRegistry methods_;
  pinbridge::detail::ServiceRegistry registry_;
  pinbridge::detail::SmpDispatcher dispatcher_;
  pinbridge::detail::SmpSession session_;
  uint8_t rx_[pinbridge::detail::SmpPacketCapacity];
  uint8_t tx_[pinbridge::detail::SmpPacketCapacity];
  pinbridge::detail::SmpSerialReceiver receiver_;
  pinbridge::detail::SmpSerialTransmitter transmitter_;
  const char* appName_;
  const char* appVersion_;
  bool active_;
  bool updating_;

  void process(uint16_t size);
  void respond(const pinbridge::detail::SmpHeader& header, size_t size);
  void error(const pinbridge::detail::SmpHeader& header, uint16_t group,
             uint16_t code, bool grouped);
  ServiceStatus standard(const pinbridge::detail::SmpHeader& header,
                         const pinbridge::detail::CborMap& request,
                         pinbridge::detail::CborWriter& reply);
  ServiceStatus metadata(uint8_t command, const pinbridge::detail::CborMap& request,
                         pinbridge::detail::CborWriter& reply);
  ServiceStatus gpioCommand(uint8_t command, const pinbridge::detail::CborMap& request,
                            pinbridge::detail::CborWriter& reply);
  ServiceStatus methodCommand(const pinbridge::detail::SmpHeader& header,
                              const pinbridge::detail::CborMap& request,
                              pinbridge::detail::CborWriter& reply);
};
