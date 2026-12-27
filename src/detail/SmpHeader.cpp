#include "SmpHeader.h"

namespace pinbridge {
namespace detail {

SmpHeaderResult SmpHeader::parseRequest(const uint8_t* packet,
                                       size_t size, SmpHeader& header) {
  if (!packet || size < SmpHeaderSize || size > SmpPacketCapacity) {
    return SmpHeaderResult::Invalid;
  }
  const uint8_t flags = packet[0];
  const uint8_t op = flags & 7;
  const uint16_t length = (uint16_t(packet[2]) << 8) | packet[3];
  if ((flags & 0xe0) || packet[1] || (op != 0 && op != 2)
      || length != size - SmpHeaderSize) {
    return SmpHeaderResult::Invalid;
  }
  header.operation = op;
  header.version = (flags >> 3) & 3;
  header.length = length;
  header.group = (uint16_t(packet[4]) << 8) | packet[5];
  header.sequence = packet[6];
  header.command = packet[7];
  if (header.version == 0) {
    return SmpHeaderResult::TooOld;
  }
  if (header.version != 1) {
    return SmpHeaderResult::TooNew;
  }
  return SmpHeaderResult::Ok;
}

bool SmpHeader::writeResponse(uint8_t* packet, size_t capacity,
                              uint16_t payloadSize) const {
  if (!packet || capacity < SmpHeaderSize
      || payloadSize > capacity - SmpHeaderSize
      || payloadSize > SmpPacketCapacity - SmpHeaderSize
      || (operation != 0 && operation != 2)) {
    return false;
  }
  packet[0] = 0x08 | (operation + 1);
  packet[1] = 0;
  packet[2] = uint8_t(payloadSize >> 8);
  packet[3] = uint8_t(payloadSize);
  packet[4] = uint8_t(group >> 8);
  packet[5] = uint8_t(group);
  packet[6] = sequence;
  packet[7] = command;
  return true;
}

} // namespace detail
} // namespace pinbridge
