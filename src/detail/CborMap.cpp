#include "CborMap.h"
#include "SmpHeader.h"

#include <string.h>

namespace pinbridge {
namespace detail {

bool CborMap::validText(const uint8_t* text, size_t size) {
  if (!text && size) return false;
  for (size_t i = 0; i < size;) {
    const uint8_t lead = text[i++];
    if (lead < 0x80) continue;
    uint8_t n;
    uint8_t low = 0x80, high = 0xbf;
    if (lead >= 0xc2 && lead <= 0xdf) n = 1;
    else if (lead >= 0xe0 && lead <= 0xef) {
      n = 2;
      if (lead == 0xe0) low = 0xa0;
      if (lead == 0xed) high = 0x9f;
    } else if (lead >= 0xf0 && lead <= 0xf4) {
      n = 3;
      if (lead == 0xf0) low = 0x90;
      if (lead == 0xf4) high = 0x8f;
    } else return false;
    if (size - i < n || text[i] < low || text[i] > high) return false;
    ++i;
    while (--n) {
      if (text[i] < 0x80 || text[i] > 0xbf) return false;
      ++i;
    }
  }
  return true;
}

bool CborMap::validKey(const char* key) {
  if (!key || !*key) return false;
  size_t i = 0;
  for (; i < 25 && key[i]; ++i) {
    const unsigned char c = key[i];
    if (c <= 0x20 || c > 0x7e) return false;
  }
  return i <= 24;
}

bool CborMap::parse(const uint8_t* data, size_t size) {
  count_ = 0;
  data_ = data;
  if (!data || !size || size > SmpPacketCapacity - SmpHeaderSize) return false;
  CborParser parser;
  CborValue root, it;
  if (cbor_parser_init(data, size, 0, &parser, &root) != CborNoError
      || !cbor_value_is_map(&root)) return false;
  if (cbor_value_is_length_known(&root)) {
    size_t n;
    if (cbor_value_get_map_length(&root, &n) != CborNoError || n > MaxFields) return false;
  }
  if (cbor_value_enter_container(&root, &it) != CborNoError) return false;
  while (!cbor_value_at_end(&it)) {
    size_t n;
    if (count_ == MaxFields || !cbor_value_is_text_string(&it)
        || cbor_value_get_string_length(&it, &n) != CborNoError || !n || n > 24
        || cbor_value_advance(&it) != CborNoError || cbor_value_at_end(&it)) return false;
    const uint8_t* valueStart = cbor_value_get_next_byte(&it);
    if (valueStart < data || size_t(valueStart - data) < n
        || size_t(valueStart - data) >= size) return false;
    const uint8_t* name = valueStart - n;
    for (size_t k = 0; k < n; ++k) {
      if (name[k] <= 0x20 || name[k] > 0x7e) return false;
    }
    for (uint8_t k = 0; k < count_; ++k) {
      if (fields_[k].keySize == n
          && !memcmp(data + fields_[k].keyOffset, name, n)) return false;
    }
    const bool text = cbor_value_is_text_string(&it);
    const bool bytes = cbor_value_is_byte_string(&it);
    size_t stringSize = 0;
    if (text || bytes) {
      if (cbor_value_get_string_length(&it, &stringSize) != CborNoError
          || stringSize > size || cbor_value_advance(&it) != CborNoError) return false;
    } else {
      if (!cbor_value_is_integer(&it) && !cbor_value_is_boolean(&it)) return false;
      if (cbor_value_advance_fixed(&it) != CborNoError) return false;
    }
    const uint8_t* end = cbor_value_get_next_byte(&it);
    if (end <= valueStart || end > data + size || stringSize > size_t(end - valueStart)
        || (text && !validText(end - stringSize, stringSize))) return false;
    fields_[count_++] = {uint8_t(name - data), uint8_t(n),
                         uint8_t(valueStart - data), uint8_t(end - data)};
  }
  return cbor_value_leave_container(&root, &it) == CborNoError
      && cbor_value_at_end(&root) && cbor_value_get_next_byte(&root) == data + size;
}

int CborMap::find(const char* key) const {
  if (!validKey(key)) return -1;
  const size_t n = strlen(key);
  for (uint8_t i = 0; i < count_; ++i) {
    if (fields_[i].keySize == n && !memcmp(data_ + fields_[i].keyOffset, key, n)) return i;
  }
  return -1;
}

bool CborMap::value(const char* key, CborParser& parser, CborValue& result) const {
  const int i = find(key);
  if (i < 0) return false;
  const Field& f = fields_[i];
  return cbor_parser_init(data_ + f.valueOffset, f.valueEnd - f.valueOffset,
                          0, &parser, &result) == CborNoError;
}

bool CborMap::getUInt(const char* key, uint64_t& result) const {
  CborParser parser;
  CborValue item;
  return value(key, parser, item) && cbor_value_is_unsigned_integer(&item)
      && cbor_value_get_uint64(&item, &result) == CborNoError;
}

bool CborMap::getInt(const char* key, int64_t& result) const {
  CborParser parser;
  CborValue item;
  return value(key, parser, item) && cbor_value_is_integer(&item)
      && cbor_value_get_int64_checked(&item, &result) == CborNoError;
}

bool CborMap::getBool(const char* key, bool& result) const {
  CborParser parser;
  CborValue item;
  return value(key, parser, item) && cbor_value_is_boolean(&item)
      && cbor_value_get_boolean(&item, &result) == CborNoError;
}

bool CborMap::string(const char* key, bool text, const uint8_t*& result, size_t& size) const {
  CborParser parser;
  CborValue item;
  const int i = find(key);
  if (i < 0 || !value(key, parser, item)
      || !(text ? cbor_value_is_text_string(&item) : cbor_value_is_byte_string(&item))
      || cbor_value_get_string_length(&item, &size) != CborNoError
      || size > size_t(fields_[i].valueEnd - fields_[i].valueOffset)) return false;
  result = data_ + fields_[i].valueEnd - size;
  return true;
}

bool CborMap::getText(const char* key, const char*& result, size_t& size) const {
  const uint8_t* bytes;
  if (!string(key, true, bytes, size)) return false;
  result = reinterpret_cast<const char*>(bytes);
  return true;
}

bool CborMap::getBytes(const char* key, const uint8_t*& result, size_t& size) const {
  return string(key, false, result, size);
}

CborWriter::CborWriter(uint8_t* buffer, size_t capacity)
    : buffer_(buffer), error_(CborNoError) {
  cbor_encoder_init(&root_, buffer, capacity, 0);
  check(cbor_encoder_create_map(&root_, &map_, CborIndefiniteLength));
}

bool CborWriter::check(CborError error) {
  if (error_ == CborNoError) error_ = error;
  return error_ == CborNoError;
}

bool CborWriter::invalid() {
  return check(CborErrorIllegalType);
}

bool CborWriter::key(const char* name) {
  if (failed()) return false;
  if (!CborMap::validKey(name)) return invalid();
  return check(cbor_encode_text_stringz(&map_, name));
}

bool CborWriter::serviceKey(const char* name, bool method) {
  if (!CborMap::validKey(name) || !strcmp(name, "sid") || !strcmp(name, "rc")
      || !strcmp(name, "err") || (method && !strcmp(name, "method"))) return invalid();
  return !failed();
}

bool CborWriter::putUInt(const char* name, uint64_t value) {
  return key(name) && check(cbor_encode_uint(&map_, value));
}

bool CborWriter::putInt(const char* name, int64_t value) {
  return key(name) && check(cbor_encode_int(&map_, value));
}

bool CborWriter::putBool(const char* name, bool value) {
  return key(name) && check(cbor_encode_boolean(&map_, value));
}

bool CborWriter::putText(const char* name, const char* value, size_t size) {
  if (size > SmpPacketCapacity - SmpHeaderSize) return check(CborErrorOutOfMemory);
  if (!CborMap::validText(reinterpret_cast<const uint8_t*>(value), size)) return invalid();
  return key(name) && check(cbor_encode_text_string(&map_, value ? value : "", size));
}

bool CborWriter::putBytes(const char* name, const uint8_t* value, size_t size) {
  if (size > SmpPacketCapacity - SmpHeaderSize) return check(CborErrorOutOfMemory);
  if (!value && size) return invalid();
  return key(name) && check(cbor_encode_byte_string(&map_, value ? value : buffer_, size));
}

bool CborWriter::putError(uint16_t group, uint16_t code) {
  CborEncoder error;
  return key("err") && check(cbor_encoder_create_map(&map_, &error, 2))
      && check(cbor_encode_text_stringz(&error, "group")) && check(cbor_encode_uint(&error, group))
      && check(cbor_encode_text_stringz(&error, "rc")) && check(cbor_encode_uint(&error, code))
      && check(cbor_encoder_close_container_checked(&map_, &error));
}

bool CborWriter::putGroups(const uint16_t* groups, uint8_t count) {
  CborEncoder array;
  if (!key("groups") || !check(cbor_encoder_create_array(&map_, &array, count))) return false;
  for (uint8_t i = 0; i < count; ++i) {
    if (!check(cbor_encode_uint(&array, groups[i]))) return false;
  }
  return check(cbor_encoder_close_container_checked(&map_, &array));
}

size_t CborWriter::finish() {
  if (failed() || !check(cbor_encoder_close_container_checked(&root_, &map_))) return 0;
  return cbor_encoder_get_buffer_size(&root_, buffer_);
}

} // namespace detail
} // namespace pinbridge
