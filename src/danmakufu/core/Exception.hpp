#pragma once
#include <stdexcept>

#include "danmakufu/core/Log.hpp"

namespace danmakufu {
class Exception : public std::runtime_error {
public:
  explicit Exception(const String &message) : std::runtime_error(message) { DNH_LOG_ERROR("{}", message); }

  static Exception fileNotFound(const path_t &path) {
    return Exception(std::format("File not found: {}", path.string()));
  }
};
} // namespace danmakufu
