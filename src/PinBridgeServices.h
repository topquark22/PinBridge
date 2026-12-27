#pragma once

#include <stddef.h>
#include <stdint.h>

// SMP operation masks for a command descriptor.
enum : uint8_t {
  ServiceRead = 1,
  ServiceWrite = 2
};

struct MethodDescriptor {
  const char* name;
  uint8_t operations; // Exactly ServiceRead or ServiceWrite.
};

struct ServiceCommand {
  uint8_t id;
  uint8_t operations;
};

struct ServiceDescriptor {
  uint16_t group;
  const char* name;
  uint16_t major;
  uint16_t minor;
  const ServiceCommand* commands;
  uint8_t commandCount;
};

// Views and builders are valid only during a registered handler call.
// Borrowed text and byte strings are length-delimited, not NUL-terminated.
class ServiceRequest {
public:
  uint8_t operation() const { return operation_; }
  uint8_t command() const { return command_; }
  uint8_t fieldCount() const;
  bool has(const char* key) const;
  bool getUInt(const char* key, uint64_t& value) const;
  bool getInt(const char* key, int64_t& value) const;
  bool getBool(const char* key, bool& value) const;
  bool getText(const char* key, const char*& value, size_t& size) const;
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

class ServiceReply {
public:
  bool putUInt(const char* key, uint64_t value);
  bool putInt(const char* key, int64_t value);
  bool putBool(const char* key, bool value);
  bool putText(const char* key, const char* value, size_t size);
  bool putBytes(const char* key, const uint8_t* value, size_t size);

private:
  friend class PinBridge;
  explicit ServiceReply(void* writer, bool method = false) : writer_(writer), method_(method) {}
  void* writer_;
  bool method_;
};

struct ServiceStatus {
  uint16_t code;
  bool groupSpecific;

  static ServiceStatus ok() { return {0, false}; }
  static ServiceStatus managementError(uint16_t code) { return {code, false}; }
  static ServiceStatus serviceError(uint16_t code) { return {code, true}; }
};

using ServiceHandler = ServiceStatus (*)(const ServiceRequest& request,
                                        ServiceReply& reply,
                                        void* context);
