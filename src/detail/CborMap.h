#pragma once

#include <TinyCBOREmbedded.h>
#include <stddef.h>
#include <stdint.h>

namespace pinbridge {
namespace detail {

// A bounded flat map of definite scalar values. Never recursively skips
// attacker-controlled containers, tags, floats or indefinite strings.
class CborMap {
public:
  static constexpr uint8_t MaxFields = 16;
  bool parse(const uint8_t* data, size_t size);
  uint8_t count() const { return count_; }
  bool has(const char* key) const { return find(key) >= 0; }
  bool getUInt(const char* key, uint64_t& value) const;
  bool getInt(const char* key, int64_t& value) const;
  bool getBool(const char* key, bool& value) const;
  bool getText(const char* key, const char*& value, size_t& size) const;
  bool getBytes(const char* key, const uint8_t*& value, size_t& size) const;
  static bool validKey(const char* key);
  static bool validText(const uint8_t* text, size_t size);

private:
  struct Field {
    uint8_t keyOffset, keySize, valueOffset, valueEnd;
  };
  const uint8_t* data_ = nullptr;
  uint8_t count_ = 0;
  Field fields_[MaxFields];
  int find(const char* key) const;
  bool value(const char* key, CborParser& parser, CborValue& result) const;
  bool string(const char* key, bool text, const uint8_t*& result, size_t& size) const;
};

// All encoding calls use caller-owned fixed storage. A sticky failure
// prevents further writes; the server replaces failed results with an error.
class CborWriter {
public:
  CborWriter(uint8_t* buffer, size_t capacity);
  bool putUInt(const char* key, uint64_t value);
  bool putInt(const char* key, int64_t value);
  bool putBool(const char* key, bool value);
  bool putText(const char* key, const char* value, size_t size);
  bool putBytes(const char* key, const uint8_t* value, size_t size);
  bool putError(uint16_t group, uint16_t code);
  bool putGroups(const uint16_t* groups, uint8_t count);
  bool serviceKey(const char* key, bool method = false);
  size_t finish();
  bool tooLarge() const { return error_ == CborErrorOutOfMemory; }
  bool failed() const { return error_ != CborNoError; }

private:
  uint8_t* const buffer_;
  CborEncoder root_, map_;
  CborError error_;
  bool check(CborError error);
  bool key(const char* name);
  bool invalid();
};

} // namespace detail
} // namespace pinbridge
