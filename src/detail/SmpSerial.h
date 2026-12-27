#pragma once

#include "../PinBridgeTransport.h"
#include "SmpHeader.h"

namespace pinbridge {
namespace detail {

constexpr uint16_t SmpAssemblyTimeoutMs = 1000;

uint16_t smpCrcUpdate(uint16_t crc, uint8_t byte);

// Caller owns the decoded packet buffer; no encoded packet is retained.
class SmpSerialReceiver {
public:
  explicit SmpSerialReceiver(uint8_t* buffer, uint16_t capacity);
  void reset();
  void expire(uint32_t now);
  bool push(uint8_t byte, uint32_t now);
  uint16_t packetSize() const { return packetSize_; }

private:
  uint8_t* const buffer_;
  const uint16_t capacity_;
  uint32_t started_;
  uint16_t expected_;
  uint16_t received_;
  uint16_t crc_;
  uint16_t wireCrc_;
  uint16_t packetSize_;
  uint8_t marker_;
  uint8_t prefixBytes_;
  uint8_t quartet_[4];
  uint8_t quartetSize_;
  uint8_t frameChars_;
  bool assembling_;
  bool inFrame_;
  bool padded_;
  bool startFrame_;
  void discard();
  void scan(uint8_t byte, uint32_t now);
  bool decoded(uint8_t byte);
  bool decodeQuartet();
};

// The packet must remain valid and unchanged until busy() is false.
class SmpSerialTransmitter {
public:
  SmpSerialTransmitter();
  bool start(const uint8_t* packet, uint16_t size);
  void reset();
  bool busy() const { return packet_ != nullptr; }
  // Consumes at most budget wire bytes; stops on transmit backpressure.
  void pump(PinBridgeTransport& transport, uint8_t budget);

private:
  const uint8_t* packet_;
  uint16_t size_;
  uint16_t crc_;
  uint16_t offset_;
  uint16_t frameEnd_;
  uint8_t phase_;
  uint8_t digit_;
  void nextFrame();
  uint8_t raw(uint16_t index) const;
  uint8_t current() const;
  void advance();
};

} // namespace detail
} // namespace pinbridge
