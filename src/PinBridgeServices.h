#pragma once

#include <stdint.h>

// SMP operation masks for a command descriptor.
enum : uint8_t {
  ServiceRead = 1,
  ServiceWrite = 2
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

// The typed CBOR request/reply API will be supplied by the codec layer.
class ServiceRequest;
class ServiceReply;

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
