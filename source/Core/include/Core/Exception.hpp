#pragma once
#include <stdexcept>

#include "Log.hpp"

class Exception : public std::runtime_error {
  public:
    explicit Exception(const std::string &message) : std::runtime_error(message) {
      Log::Error() << message;
    }
};
