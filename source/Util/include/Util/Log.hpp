#pragma once

#include <Corrade/Utility/Debug.h>
#include <Corrade/Utility/DebugStl.h>

namespace Log {
inline auto Debug() { return Corrade::Utility::Debug{}; }
inline auto Warning() { return Corrade::Utility::Warning{}; }
inline auto Error() { return Corrade::Utility::Error{}; }
inline auto Fatal() { return Corrade::Utility::Fatal{}; }
} // namespace Log