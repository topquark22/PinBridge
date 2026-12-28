#pragma once

#include <stdint.h>

/**
 * @brief Interface for a caller-supplied, ordered byte transport.
 *
 * Implement this interface to use an alternative serial byte stream.
 * I/O must be non-blocking; PinBridge handles framing and backpressure.
 * Keep the transport alive for the lifetime of its PinBridge instance.
 */
class PinBridgeTransport {
public:
  /** @brief Virtual destructor for derived transports. */
  virtual ~PinBridgeTransport() {}

  /**
   * @brief Initialize the transport.
   * @param baud Requested baud rate (115200 for the current controller).
   * @return true if initialized; false if startup failed.
   */
  virtual bool begin(unsigned long baud) = 0;

  /** @brief Stop the transport and release its own I/O resources. */
  virtual void end() = 0;

  /**
   * @brief Read one incoming byte without waiting for data.
   * @return An unsigned byte as an int (0–255), or -1 if none is available.
   */
  virtual int readByte() = 0;

  /**
   * @brief Attempt to transmit one byte without waiting for capacity.
   * @param byte Byte to transmit.
   * @return true if the byte was accepted; false if no byte was consumed.
   *
   * On false, PinBridge may retry the same byte in a later update().
   */
  virtual bool writeByte(uint8_t byte) = 0;
};
