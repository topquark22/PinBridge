#pragma once

#include <stddef.h>
#include <stdint.h>

/** @brief Operation masks for registration, not request.operation() wire values. */
enum : uint8_t {
  ServiceRead = 1, /**< Declares a read/query operation. */
  ServiceWrite = 2 /**< Declares a write/action operation. */
};

/**
 * @brief Descriptor for a named RPC operation registered with registerMethod().
 *
 * Keep the descriptor and its name valid and unchanged for the lifetime
 * of registration. Names follow the same format as resource names, but
 * use a separate registry namespace.
 */
struct MethodDescriptor {
  /** @brief Borrowed, case-sensitive NUL-terminated name (1–24 ASCII characters). */
  const char* name;

  /** @brief Exactly one of ServiceRead or ServiceWrite (not both). */
  uint8_t operations;
};

/** @brief One command available in a custom SMP service. */
struct ServiceCommand {
  /** @brief Command ID (0–255), unique within its service command table. */
  uint8_t id;

  /** @brief ServiceRead, ServiceWrite, or their bitwise combination. */
  uint8_t operations;
};

/**
 * @brief Immutable descriptor for a versioned, application-defined SMP service.
 *
 * Register it with registerService() and provide a non-null handler.
 * The descriptor, name and command table are borrowed; keep them valid
 * and unchanged for the lifetime of registration.
 */
struct ServiceDescriptor {
  /** @brief Custom SMP group ID (256–65535), unique on this controller. */
  uint16_t group;

  /** @brief NUL-terminated contract name (1–40 printable non-space ASCII characters). */
  const char* name;

  /** @brief Major version of the service contract, independent of library versions. */
  uint16_t major;

  /** @brief Minor version of the service contract. */
  uint16_t minor;

  /** @brief Pointer to a non-null command table with unique command IDs. */
  const ServiceCommand* commands;

  /** @brief Number of entries in commands (1–255). */
  uint8_t commandCount;
};

/**
 * @brief Read-only view of a method or custom-service application request.
 *
 * Valid only during the registered handler call. Keys are NUL-terminated
 * printable non-space ASCII strings of 1–24 characters. Protocol fields
 * sid, rc and err (and method for named methods) are not accessible.
 * Getters return false for missing, reserved or incompatible fields;
 * use output arguments only on success. Borrowed text and binary data
 * are length-delimited and valid only until the handler returns.
 */
class ServiceRequest {
public:
  /**
   * @brief Return the SMP wire operation of the current request.
   * @return 0 for READ, 2 for WRITE (not the registration mask values).
   */
  uint8_t operation() const { return operation_; }
  /**
   * @brief Return the SMP command ID.
   * @return The service's numeric command ID, or 2 for a named method call.
   */
  uint8_t command() const { return command_; }
  /**
   * @brief Count application argument fields, excluding routing fields.
   * @return Number of fields available to the handler.
   */
  uint8_t fieldCount() const;
  /**
   * @brief Test whether an accessible argument exists.
   * @param key Argument name.
   * @return true if present, false if missing or reserved.
   */
  bool has(const char* key) const;
  /**
   * @brief Read an unsigned CBOR integer.
   * @param key Argument name.
   * @param value Output value (0 through UINT64_MAX).
   * @return true if the field is an accessible unsigned integer.
   */
  bool getUInt(const char* key, uint64_t& value) const;
  /**
   * @brief Read a CBOR integer representable as int64_t.
   * @param key Argument name.
   * @param value Output value (INT64_MIN through INT64_MAX).
   * @return true if the integer is present and representable.
   */
  bool getInt(const char* key, int64_t& value) const;
  /**
   * @brief Read a CBOR Boolean (not an integer 0 or 1).
   * @param key Argument name.
   * @param value Output Boolean value.
   * @return true if the field is an accessible Boolean.
   */
  bool getBool(const char* key, bool& value) const;
  /**
   * @brief Read UTF-8 text as a borrowed, length-delimited string.
   * @param key Argument name.
   * @param value Output pointer to text; not NUL-terminated.
   * @param size Output byte count, which may be zero.
   * @return true if the field is an accessible text string.
   *
   * Copy the bytes before returning from the handler if they must persist.
   * Do not use strlen() on the returned pointer.
   */
  bool getText(const char* key, const char*& value, size_t& size) const;
  /**
   * @brief Read a borrowed CBOR byte string.
   * @param key Argument name.
   * @param value Output pointer to binary data.
   * @param size Output byte count, which may be zero.
   * @return true if the field is an accessible byte string.
   *
   * Copy the data if it must persist beyond the handler call.
   */
  bool getBytes(const char* key, const uint8_t*& value, size_t& size) const;

private:
  friend class PinBridge;
  ServiceRequest(const void* map, uint8_t operation, uint8_t command, bool method = false)
      : map_(map), operation_(operation), command_(command), method_(method) {}
  const void* map_;
  uint8_t operation_;
  uint8_t command_;
  bool method_;
};

/**
 * @brief Encode typed application result fields into the bounded reply buffer.
 *
 * Valid only within a registered handler. Write each key once, using
 * the same key syntax and reserved-field rules as ServiceRequest.
 * A failed write is sticky and prevents a successful reply. Check the
 * return values; duplicate keys and the full map are validated before
 * transmission. PinBridge supplies the session field automatically.
 */
class ServiceReply {
public:
  /**
   * @brief Append an unsigned integer result.
   * @param key Result field name.
   * @param value Unsigned value.
   * @return true if encoded; false on an invalid key or encoding failure.
   */
  bool putUInt(const char* key, uint64_t value);
  /**
   * @brief Append a signed integer result.
   * @param key Result field name.
   * @param value Signed value.
   * @return true if encoded; false on an invalid key or encoding failure.
   */
  bool putInt(const char* key, int64_t value);
  /**
   * @brief Append a Boolean result.
   * @param key Result field name.
   * @param value Boolean value.
   * @return true if encoded; false on an invalid key or encoding failure.
   */
  bool putBool(const char* key, bool value);
  /**
   * @brief Append a UTF-8 text result using an explicit byte count.
   * @param key Result field name.
   * @param value Pointer to text (nullptr only for an empty string).
   * @param size Exact byte count; no NUL terminator is required.
   * @return true if encoded; false on invalid text, key or encoding failure.
   */
  bool putText(const char* key, const char* value, size_t size);
  /**
   * @brief Append a binary result using an explicit byte count.
   * @param key Result field name.
   * @param value Pointer to binary data (nullptr only for an empty string).
   * @param size Number of bytes to encode.
   * @return true if encoded; false on an invalid argument or encoding failure.
   */
  bool putBytes(const char* key, const uint8_t* value, size_t size);

private:
  friend class PinBridge;
  explicit ServiceReply(void* writer, bool method = false) : writer_(writer), method_(method) {}
  void* writer_;
  bool method_;
};

/**
 * @brief Result of a registered method or custom-service handler.
 *
 * Return success or a nonzero error using the factories below. A
 * nonzero status replaces any partially built result with an error reply.
 */
struct ServiceStatus {
  /** @brief Zero for success, otherwise the error number. */
  uint16_t code;

  /** @brief true for a group-specific error, false for a management status. */
  bool groupSpecific;

  /** @brief Return a successful status; the reply may have zero result fields. */
  static ServiceStatus ok() { return {0, false}; }

  /**
   * @brief Return a standard SMP management error.
   * @param code Documented nonzero management error number.
   * @return A non-group-specific error status.
   */
  static ServiceStatus managementError(uint16_t code) { return {code, false}; }

  /**
   * @brief Return an error specific to the current service group.
   * @param code Nonzero application error number; for named methods use 256–65535.
   * @return A group-specific error status.
   */
  static ServiceStatus serviceError(uint16_t code) { return {code, true}; }
};

/**
 * @brief Callback signature for named methods and custom services.
 *
 * The handler receives the validated request, a reply builder and the
 * optional registered context. Validate application-specific arguments
 * before performing side effects. Return a ServiceStatus and do not
 * retain the request, reply or their borrowed data after returning.
 * The callback runs synchronously in PinBridge::update().
 */
using ServiceHandler = ServiceStatus (*)(const ServiceRequest& request,
                                        ServiceReply& reply,
                                        void* context);
