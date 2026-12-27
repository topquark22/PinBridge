#pragma once

#include <stddef.h>
#include <stdint.h>

namespace pinbridge {
namespace detail {

constexpr uint8_t SmpHeaderSize = 8;
constexpr uint16_t SmpPacketCapacity = 128;

enum class SmpHeaderResult : uint8_t {
  Ok, Invalid, TooOld, TooNew
};

struct SmpHeader {
  uint8_t operation;
  uint8_t version;
  uint16_t length;
  uint16_t group;
  uint8_t sequence;
  uint8_t command;

  // Version errors preserve the parsed header for an SMP error response.
  static SmpHeaderResult parseRequest(const uint8_t* packet,
                                      size_t size, SmpHeader& header);
  bool writeResponse(uint8_t* packet, size_t capacity,
                     uint16_t payloadSize) const;
};

} // namespace detail
} // namespace pinbridge
