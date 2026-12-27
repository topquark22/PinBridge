#include "SmpSerial.h"

namespace pinbridge {
namespace detail {

namespace {

constexpr uint8_t FrameChars = 124;
constexpr uint8_t FrameRaw = 93;
constexpr uint8_t Padding = 64;

int decode(uint8_t c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  if (c == '=') return Padding;
  return -1;
}

uint8_t encode(uint8_t value) {
  if (value < 26) return 'A' + value;
  if (value < 52) return 'a' + value - 26;
  if (value < 62) return '0' + value - 52;
  return value == 62 ? '+' : '/';
}

} // namespace

uint16_t smpCrcUpdate(uint16_t crc, uint8_t byte) {
  crc ^= uint16_t(byte) << 8;
  for (uint8_t i = 0; i < 8; ++i) {
    crc = (crc & 0x8000) ? uint16_t((crc << 1) ^ 0x1021)
                         : uint16_t(crc << 1);
  }
  return crc;
}

SmpSerialReceiver::SmpSerialReceiver(uint8_t* buffer, uint16_t capacity)
    : buffer_(buffer), capacity_(capacity <= SmpPacketCapacity ? capacity : 0) {
  reset();
}

void SmpSerialReceiver::discard() {
  started_ = 0;
  expected_ = 0;
  received_ = 0;
  crc_ = 0;
  wireCrc_ = 0;
  marker_ = 0;
  prefixBytes_ = 0;
  quartetSize_ = 0;
  frameChars_ = 0;
  assembling_ = false;
  inFrame_ = false;
  padded_ = false;
  startFrame_ = false;
}

void SmpSerialReceiver::reset() {
  discard();
  packetSize_ = 0;
}

void SmpSerialReceiver::expire(uint32_t now) {
  if (assembling_ && uint32_t(now - started_) >= SmpAssemblyTimeoutMs) {
    discard();
  }
}

void SmpSerialReceiver::scan(uint8_t byte, uint32_t now) {
  if (marker_ == 0x06 && byte == 0x09) {
    discard();
    packetSize_ = 0;
    started_ = now;
    assembling_ = true;
    inFrame_ = true;
    startFrame_ = true;
  } else if (marker_ == 0x04 && byte == 0x14 && assembling_
             && prefixBytes_ == 2 && received_ < expected_) {
    marker_ = 0;
    inFrame_ = true;
    startFrame_ = false;
    frameChars_ = 0;
    quartetSize_ = 0;
    padded_ = false;
  } else {
    marker_ = byte == 0x06 || byte == 0x04 ? byte : 0;
    // Only a new start marker or a continuation marker immediately after
    // a completed fragment can maintain an assembly.
    if (assembling_ && marker_ != 0x04) {
      const uint8_t candidate = marker_;
      discard();
      marker_ = candidate;
    }
  }
}

bool SmpSerialReceiver::decoded(uint8_t byte) {
  if (prefixBytes_ < 2) {
    if (!startFrame_) return false;
    expected_ = uint16_t((expected_ << 8) | byte);
    ++prefixBytes_;
    return prefixBytes_ != 2
        || (buffer_ && expected_ >= SmpHeaderSize + 2
            && expected_ - 2 <= capacity_);
  }
  if (received_ >= expected_) return false;
  if (received_ < expected_ - 2) {
    buffer_[received_] = byte;
    crc_ = smpCrcUpdate(crc_, byte);
  } else {
    wireCrc_ = uint16_t((wireCrc_ << 8) | byte);
  }
  ++received_;
  return true;
}

bool SmpSerialReceiver::decodeQuartet() {
  const uint8_t a = quartet_[0], b = quartet_[1];
  const uint8_t c = quartet_[2], d = quartet_[3];
  if (a == Padding || b == Padding) return false;
  if (c == Padding) {
    if (d != Padding || (b & 0x0f)) return false;
    padded_ = true;
    return decoded(uint8_t((a << 2) | (b >> 4)));
  }
  if (d == Padding && (c & 3)) return false;
  if (!decoded(uint8_t((a << 2) | (b >> 4)))
      || !decoded(uint8_t((b << 4) | (c >> 2)))) return false;
  if (d == Padding) {
    padded_ = true;
    return true;
  }
  return decoded(uint8_t((c << 6) | d));
}

bool SmpSerialReceiver::push(uint8_t byte, uint32_t now) {
  expire(now);
  if (!inFrame_) {
    scan(byte, now);
    return false;
  }
  if (byte == '\n') {
    if (!frameChars_ || quartetSize_ || prefixBytes_ != 2) {
      discard();
      return false;
    }
    inFrame_ = false;
    if (received_ != expected_) return false;
    const bool valid = crc_ == wireCrc_;
    const uint16_t size = expected_ - 2;
    discard();
    if (valid) packetSize_ = size;
    return valid;
  }
  const int digit = decode(byte);
  if (digit < 0 || padded_ || frameChars_ >= FrameChars) {
    discard();
    scan(byte, now);
    return false;
  }
  ++frameChars_;
  quartet_[quartetSize_++] = uint8_t(digit);
  if (quartetSize_ == 4) {
    quartetSize_ = 0;
    if (!decodeQuartet()) discard();
  }
  return false;
}

SmpSerialTransmitter::SmpSerialTransmitter() {
  reset();
}

void SmpSerialTransmitter::reset() {
  packet_ = nullptr;
  size_ = crc_ = offset_ = frameEnd_ = 0;
  phase_ = digit_ = 0;
}

bool SmpSerialTransmitter::start(const uint8_t* packet, uint16_t size) {
  if (busy() || !packet || size < SmpHeaderSize || size > SmpPacketCapacity) {
    return false;
  }
  packet_ = packet;
  size_ = size;
  crc_ = 0;
  for (uint16_t i = 0; i < size; ++i) {
    crc_ = smpCrcUpdate(crc_, packet[i]);
  }
  offset_ = 0;
  nextFrame();
  return true;
}

void SmpSerialTransmitter::nextFrame() {
  uint16_t remaining = size_ + 4 - offset_;
  uint16_t count = remaining > FrameRaw ? FrameRaw : remaining;
  // Keep the two CRC bytes together in the final fragment, with body data.
  if (remaining > FrameRaw && remaining - count < 3) count = remaining - 3;
  frameEnd_ = offset_ + count;
  phase_ = digit_ = 0;
}

uint8_t SmpSerialTransmitter::raw(uint16_t index) const {
  if (index == 0) return uint8_t((size_ + 2) >> 8);
  if (index == 1) return uint8_t(size_ + 2);
  if (index < size_ + 2) return packet_[index - 2];
  if (index == size_ + 2) return uint8_t(crc_ >> 8);
  return uint8_t(crc_);
}

uint8_t SmpSerialTransmitter::current() const {
  if (phase_ == 0) return offset_ == 0 ? 0x06 : 0x04;
  if (phase_ == 1) return offset_ == 0 ? 0x09 : 0x14;
  if (phase_ == 3) return '\n';
  const uint16_t remaining = frameEnd_ - offset_;
  const uint8_t a = raw(offset_);
  const uint8_t b = remaining > 1 ? raw(offset_ + 1) : 0;
  const uint8_t c = remaining > 2 ? raw(offset_ + 2) : 0;
  switch (digit_) {
    case 0: return encode(a >> 2);
    case 1: return encode(uint8_t(((a & 3) << 4) | (b >> 4)));
    case 2: return remaining > 1 ? encode(uint8_t(((b & 15) << 2) | (c >> 6))) : '=';
    default: return remaining > 2 ? encode(c & 63) : '=';
  }
}

void SmpSerialTransmitter::advance() {
  if (phase_ < 2) {
    ++phase_;
  } else if (phase_ == 2) {
    if (++digit_ == 4) {
      digit_ = 0;
      const uint16_t remaining = frameEnd_ - offset_;
      offset_ += remaining > 3 ? 3 : remaining;
      if (offset_ == frameEnd_) phase_ = 3;
    }
  } else if (offset_ == size_ + 4) {
    reset();
  } else {
    nextFrame();
  }
}

void SmpSerialTransmitter::pump(PinBridgeTransport& transport, uint8_t budget) {
  while (busy() && budget--) {
    if (!transport.writeByte(current())) return;
    advance();
  }
}

} // namespace detail
} // namespace pinbridge
