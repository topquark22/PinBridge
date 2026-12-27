#include "../PinBridgeServices.h"
#include "CborMap.h"

#include <string.h>

using pinbridge::detail::CborMap;
using pinbridge::detail::CborWriter;

namespace {
bool accessible(const char* key, bool method) {
  return key && strcmp(key, "sid") && strcmp(key, "rc") && strcmp(key, "err")
      && (!method || strcmp(key, "method"));
}
}

uint8_t ServiceRequest::fieldCount() const {
  const CborMap& map = *static_cast<const CborMap*>(map_);
  return map.count() - (map.has("sid") ? 1 : 0)
      - (method_ && map.has("method") ? 1 : 0);
}

bool ServiceRequest::has(const char* key) const {
  return accessible(key, method_) && static_cast<const CborMap*>(map_)->has(key);
}

bool ServiceRequest::getUInt(const char* key, uint64_t& value) const {
  return accessible(key, method_) && static_cast<const CborMap*>(map_)->getUInt(key, value);
}

bool ServiceRequest::getInt(const char* key, int64_t& value) const {
  return accessible(key, method_) && static_cast<const CborMap*>(map_)->getInt(key, value);
}

bool ServiceRequest::getBool(const char* key, bool& value) const {
  return accessible(key, method_) && static_cast<const CborMap*>(map_)->getBool(key, value);
}

bool ServiceRequest::getText(const char* key, const char*& value, size_t& size) const {
  return accessible(key, method_) && static_cast<const CborMap*>(map_)->getText(key, value, size);
}

bool ServiceRequest::getBytes(const char* key, const uint8_t*& value, size_t& size) const {
  return accessible(key, method_) && static_cast<const CborMap*>(map_)->getBytes(key, value, size);
}

bool ServiceReply::putUInt(const char* key, uint64_t value) {
  CborWriter& writer = *static_cast<CborWriter*>(writer_);
  return writer.serviceKey(key, method_) && writer.putUInt(key, value);
}

bool ServiceReply::putInt(const char* key, int64_t value) {
  CborWriter& writer = *static_cast<CborWriter*>(writer_);
  return writer.serviceKey(key, method_) && writer.putInt(key, value);
}

bool ServiceReply::putBool(const char* key, bool value) {
  CborWriter& writer = *static_cast<CborWriter*>(writer_);
  return writer.serviceKey(key, method_) && writer.putBool(key, value);
}

bool ServiceReply::putText(const char* key, const char* value, size_t size) {
  CborWriter& writer = *static_cast<CborWriter*>(writer_);
  return writer.serviceKey(key, method_) && writer.putText(key, value, size);
}

bool ServiceReply::putBytes(const char* key, const uint8_t* value, size_t size) {
  CborWriter& writer = *static_cast<CborWriter*>(writer_);
  return writer.serviceKey(key, method_) && writer.putBytes(key, value, size);
}
