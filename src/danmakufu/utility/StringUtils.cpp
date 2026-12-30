#include "danmakufu/utility/StringUtils.hpp"

#include <charconv>

using namespace danmakufu;

//*******************************************************************
// StringUtils
//*******************************************************************
#define CRET(x)                                                                                                        \
  res = x;                                                                                                             \
  break;

ParseResult StringUtils::parseEscapeSequence(const Str sv) {
  if (sv.empty()) return {.value = '\0', .remaining = sv};

  // If not an escape sequence, return the char and move forward 1
  if (const char first = sv.at(0); first != '\\' || sv.size() < 2) {
    return {.value = first, .remaining = sv.substr(1)};
  }

  // We have an escape sequence
  const char lead = sv.at(1);
  const Str rest = sv.substr(2);

  switch (lead) {
  case '\"':
    return {.value = '\"', .remaining = rest};
  case '\'':
    return {.value = '\'', .remaining = rest};
  case '\\':
    return {.value = '\\', .remaining = rest};
  case 'f':
    return {.value = '\f', .remaining = rest};
  case 'n':
    return {.value = '\n', .remaining = rest};
  case 'r':
    return {.value = '\r', .remaining = rest};
  case 't':
    return {.value = '\t', .remaining = rest};
  case 'v':
    return {.value = '\v', .remaining = rest};
  case '0':
    return {.value = '\0', .remaining = rest};
  case 'x': {
    // Use std::from_chars for fast, non-allocating conversion
    unsigned int hex_val = 0;
    if (auto [ptr, ec] = std::from_chars(rest.data(), rest.data() + rest.size(), hex_val, 16); ec == std::errc{}) {
      // Update remaining view based on how many characters from_chars consumed
      const size_t consumed = ptr - rest.data();
      return {.value = static_cast<char>(hex_val), .remaining = rest.substr(consumed)};
    }
    return {.value = 'x', .remaining = rest}; // Fallback if \x is followed by non-hex
  }
  default:
    return {.value = lead, .remaining = rest};
  }
}

#undef CRET

String StringUtils::parseStringWithEscape(Str str) {
  String res;
  res.reserve(str.size()); // Avoid multiple reallocations

  while (!str.empty()) {
    auto [ch, remaining] = parseEscapeSequence(str);
    res += ch;
    str = remaining;
  }
  return res;
}

String StringUtils::join(Str separator, const ReadOnlySpan<Str> values) {
  return values | views::join_with(separator) | ranges::to<String>();
}

String StringUtils::join(char separator, const ReadOnlySpan<Str> values) {
  return values | views::join_with(separator) | ranges::to<String>();
}

String StringUtils::replace(Str input, const Str oldValue, const Str newValue) {
  if (oldValue.empty()) return String(input);
  String result;
  size_t lastPos = 0;
  size_t findPos = 0;
  while ((findPos = input.find(oldValue, lastPos)) != Str::npos) {
    result.append(input.substr(lastPos, findPos - lastPos)).append(newValue);
    lastPos = findPos + oldValue.size();
  }
  return result.append(input.substr(lastPos));
}

String StringUtils::replace(const Str input, const char oldChar, const char newChar) {
  String result(input);
  ranges::replace(result, oldChar, newChar);
  return result;
}

Vec<String> StringUtils::split(Str input, char separator, const StringSplitOptions options) {
  auto parts = input | views::split(separator) | views::transform([](auto &&r) { return String(Str(r)); });

  if (options == StringSplitOptions::RemoveEmptyEntries) {
    return parts | views::filter([](const String &s) { return !s.empty(); }) | ranges::to<Vec<String>>();
  }
  return parts | ranges::to<Vec<String>>();
}

Vec<String> StringUtils::split(Str input, Str separator, const StringSplitOptions options) {
  auto parts = input | views::split(separator) | views::transform([](auto &&r) { return String(Str(r)); });

  if (options == StringSplitOptions::RemoveEmptyEntries) {
    return parts | views::filter([](const String &s) { return !s.empty(); }) | ranges::to<Vec<String>>();
  }
  return parts | ranges::to<Vec<String>>();
}

String StringUtils::trimStart(Str input) {
  const auto start = ranges::find_if_not(input, [](const unsigned char c) { return std::isspace(c); });
  return String(input.substr(std::distance(input.begin(), start)));
}

String StringUtils::trimStart(const Str input, const char trimChar) {
  const size_t start = input.find_first_not_of(trimChar);
  return start == Str::npos ? "" : String(input.substr(start));
}

String StringUtils::trimEnd(Str input) {
  const size_t last = input.find_last_not_of(" \t\n\v\f\r"); // the characters std::isspace() accepts in the C locale
  return String(input.substr(0, last == Str::npos ? 0 : last + 1));
}

String StringUtils::trimEnd(const Str input, const char trimChar) {
  const size_t end = input.find_last_not_of(trimChar);
  return end == Str::npos ? "" : String(input.substr(0, end + 1));
}

String StringUtils::toUpper(Str input) {
  return input | views::transform([](const unsigned char c) { return static_cast<char>(std::toupper(c)); }) |
         ranges::to<String>();
}

String StringUtils::toLower(Str input) {
  return input | views::transform([](const unsigned char c) { return static_cast<char>(std::tolower(c)); }) |
         ranges::to<String>();
}
