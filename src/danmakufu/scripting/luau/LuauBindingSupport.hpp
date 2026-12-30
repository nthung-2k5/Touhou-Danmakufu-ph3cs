#pragma once

#include <type_traits>

#include "danmakufu/stage/Events.hpp"

#include <lua.h>
#include <lualib.h>

#include <vector>

// What the generated Luau bindings (LuauBindings.g.cpp) are built from.
namespace danmakufu::luau {
inline const char *checkCString(lua_State *L, const int index) { return luaL_checkstring(L, index); }

// Luau numbers are doubles; the C side wants the integer. A fractional number is cut, as the C# P/Invoke of a (cast) double was.
template <class T> T checkInteger(lua_State *L, const int index) {
  return static_cast<T>(static_cast<int64_t>(luaL_checknumber(L, index)));
}

// A buffer length asked for by a script: not negative, and never beyond what makes sense for the call.
inline usize clampBuffer(const double wanted, const usize cap) {
  if (!(wanted > 0)) return 0;
  return wanted > static_cast<double>(cap) ? cap : static_cast<usize>(wanted);
}

// The numbers of a Luau array (a missing argument or nil is an empty one).
template <class T> std::vector<T> readNumberArray(lua_State *L, const int index, const usize cap) {
  std::vector<T> values;
  if (lua_isnoneornil(L, index)) return values;

  luaL_checktype(L, index, LUA_TTABLE);
  const auto length = static_cast<usize>(lua_objlen(L, index));
  if (length > cap) luaL_error(L, "bad argument #%d (an array of at most %d numbers is expected)", index, static_cast<int>(cap));

  values.reserve(length);
  for (usize i = 1; i <= length; ++i) {
    lua_rawgeti(L, index, static_cast<int>(i));
    const double number = luaL_checknumber(L, -1);
    // (a float array keeps the fractions: the shader values and the pattern-shot transform numbers are mostly not whole)
    if constexpr (std::is_floating_point_v<T>) {
      values.push_back(static_cast<T>(number));
    } else {
      values.push_back(static_cast<T>(static_cast<int64_t>(number)));
    }
    lua_pop(L, 1);
  }
  return values;
}

template <class T> void pushNumbers(lua_State *L, const std::vector<T> &values, const usize count) {
  const usize n = std::min(count, values.size());
  lua_createtable(L, static_cast<int>(n), 0);
  for (usize i = 0; i < n; ++i) {
    lua_pushnumber(L, static_cast<double>(values[i]));
    lua_rawseti(L, -2, static_cast<int>(i + 1));
  }
}

// Each event as a table { kind, hitType, objectId, a, b, x, y, value } (the fields of stage::Event).
inline void pushEvents(lua_State *L, const std::vector<stage::Event> &events, const usize count) {
  const usize n = std::min(count, events.size());
  lua_createtable(L, static_cast<int>(n), 0);
  for (usize i = 0; i < n; ++i) {
    const stage::Event &e = events[i];
    lua_createtable(L, 0, 8);
    const auto field = [&](const char *name, const double value) {
      lua_pushnumber(L, value);
      lua_setfield(L, -2, name);
    };
    field("kind", static_cast<double>(e.type));
    field("hitType", e.hitType);
    field("objectId", e.objectId);
    field("a", e.a);
    field("b", e.b);
    field("x", e.x);
    field("y", e.y);
    field("value", e.value);
    lua_rawseti(L, -2, static_cast<int>(i + 1));
  }
}
} // namespace danmakufu::luau
