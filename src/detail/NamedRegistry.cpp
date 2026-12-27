#include "NamedRegistry.h"

#include <string.h>

namespace pinbridge {
namespace detail {

namespace {

bool alphanumeric(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
      || (c >= '0' && c <= '9');
}

size_t nameLength(const char* name) {
  if (!name) return 0;
  size_t length = 0;
  while (length < 25 && name[length]) ++length;
  return length;
}

bool matches(const char* stored, const char* name, size_t length) {
  return strlen(stored) == length && !memcmp(stored, name, length);
}

} // namespace

bool validName(const char* name, size_t length) {
  if (!name || !length || length > 24 || !alphanumeric(name[0])) return false;
  for (size_t i = 1; i < length; ++i) {
    const char c = name[i];
    if (!alphanumeric(c) && c != '_' && c != '.' && c != '-') return false;
  }
  return true;
}

bool ResourceRegistry::add(const ResourceDescriptor& descriptor, void* context) {
  const size_t length = nameLength(descriptor.name);
  if (count_ == Capacity || !validName(descriptor.name, length)
      || find(descriptor.name, length) || !capabilities(descriptor)
      || (descriptor.modes & ~(ResourceModeInput | ResourceModeInputPullUp | ResourceModeOutput))
      || bool(descriptor.configure) != bool(descriptor.modes)) return false;
  entries_[count_++] = {&descriptor, context};
  return true;
}

const ResourceEntry* ResourceRegistry::at(uint16_t index) const {
  return index < count_ ? &entries_[index] : nullptr;
}

const ResourceEntry* ResourceRegistry::find(const char* name, size_t length) const {
  if (!validName(name, length)) return nullptr;
  for (uint8_t i = 0; i < count_; ++i) {
    if (matches(entries_[i].descriptor->name, name, length)) return &entries_[i];
  }
  return nullptr;
}

uint8_t ResourceRegistry::capabilities(const ResourceDescriptor& descriptor) {
  return (descriptor.read ? 1 : 0) | (descriptor.write ? 2 : 0)
      | (descriptor.analog ? 4 : 0) | (descriptor.pwm ? 8 : 0)
      | (descriptor.configure ? uint8_t(descriptor.modes << 4) : 0)
      | (descriptor.release ? 128 : 0);
}

bool MethodRegistry::add(const MethodDescriptor& descriptor, ServiceHandler handler,
                         void* context) {
  const size_t length = nameLength(descriptor.name);
  if (count_ == Capacity || !handler || !validName(descriptor.name, length)
      || find(descriptor.name, length)
      || (descriptor.operations != ServiceRead && descriptor.operations != ServiceWrite)) {
    return false;
  }
  entries_[count_++] = {&descriptor, handler, context};
  return true;
}

const MethodEntry* MethodRegistry::at(uint16_t index) const {
  return index < count_ ? &entries_[index] : nullptr;
}

const MethodEntry* MethodRegistry::find(const char* name, size_t length) const {
  if (!validName(name, length)) return nullptr;
  for (uint8_t i = 0; i < count_; ++i) {
    if (matches(entries_[i].descriptor->name, name, length)) return &entries_[i];
  }
  return nullptr;
}

} // namespace detail
} // namespace pinbridge
