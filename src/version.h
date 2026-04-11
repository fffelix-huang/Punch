#ifndef PUNCH_VERSION_H_
#define PUNCH_VERSION_H_

#include <cstdint>
#include <format>
#include <string>

#include "version.inc"

uint32_t GetVersionInt(int major = PUNCH_VERSION_MAJOR,
                       int minor = PUNCH_VERSION_MINOR) {
  return major * 1000 + minor;
}

std::string GetVersionString(int major = PUNCH_VERSION_MAJOR,
                             int minor = PUNCH_VERSION_MINOR,
                             std::string_view postfix = PUNCH_VERSION_POSTFIX) {
  if (postfix.empty()) {
    return std::format("{}.{}", major, minor);
  }
  return std::format("{}.{}-{}", major, minor, postfix);
}

#endif  // PUNCH_VERSION_H_
