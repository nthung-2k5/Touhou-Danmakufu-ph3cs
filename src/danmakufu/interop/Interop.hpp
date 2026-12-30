#pragma once

// Marks a function of the engine's C ABI: what scripts reach through the generated bindings (tools/gen_bindings.py reads these
// declarations and writes the Luau table `native` and its editor definitions). Plain C functions with simple parameter types, so
// that a signature can be described in one place; they are called in-process, nothing is exported from the executable.
#define DNH_INTEROP_API extern "C"

namespace danmakufu {
// Ownership scope of script-created render objects and sound players.
// Stage-scoped resources are torn down by ScriptWorld::resetStage() between stages;
// Package-scoped resources survive stage transitions and are only cleared on full ScriptWorld::reset().
// Hud-scoped ones are what a package's HUD makes: they survive stages too, but are shown, hidden and cleared together.
enum class ResourceScope : uint8_t {
  Package = 0,
  Stage = 1,
  Hud = 2,
};
} // namespace danmakufu
