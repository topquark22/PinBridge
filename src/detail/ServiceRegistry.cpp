#include "ServiceRegistry.h"

namespace pinbridge {
namespace detail {

bool ServiceRegistry::valid(const ServiceDescriptor& descriptor) {
  if (descriptor.group < 256 || !descriptor.name
      || !descriptor.commands || !descriptor.commandCount) return false;
  // Names are borrowed ASCII contract identifiers, maximum 40 bytes.
  uint8_t length = 0;
  while (length < 41 && descriptor.name[length]) {
    const unsigned char c = descriptor.name[length++];
    if (c <= 0x20 || c > 0x7e) return false;
  }
  if (!length || length > 40) return false;
  for (uint8_t i = 0; i < descriptor.commandCount; ++i) {
    const ServiceCommand& command = descriptor.commands[i];
    if (!command.operations || (command.operations & ~(ServiceRead | ServiceWrite))) {
      return false;
    }
    for (uint8_t j = 0; j < i; ++j) {
      if (descriptor.commands[j].id == command.id) return false;
    }
  }
  return true;
}

bool ServiceRegistry::add(const ServiceDescriptor& descriptor,
                          ServiceHandler handler, void* context) {
  if (!handler || count_ == Capacity || find(descriptor.group)
      || !valid(descriptor)) return false;
  entries_[count_++] = {&descriptor, handler, context};
  return true;
}

const ServiceEntry* ServiceRegistry::at(uint8_t index) const {
  return index < count_ ? &entries_[index] : nullptr;
}

const ServiceEntry* ServiceRegistry::find(uint16_t group) const {
  for (uint8_t i = 0; i < count_; ++i) {
    if (entries_[i].descriptor->group == group) return &entries_[i];
  }
  return nullptr;
}

bool ServiceRegistry::supports(const ServiceDescriptor& descriptor,
                               uint8_t command, uint8_t smpOperation) {
  if (smpOperation != 0 && smpOperation != 2) return false;
  const uint8_t mask = smpOperation == 0 ? ServiceRead : ServiceWrite;
  for (uint8_t i = 0; i < descriptor.commandCount; ++i) {
    if (descriptor.commands[i].id == command) {
      return (descriptor.commands[i].operations & mask) != 0;
    }
  }
  return false;
}

} // namespace detail
} // namespace pinbridge
