#pragma once

// Marks a function of the engine's C ABI: what scripts reach through the generated bindings (tools/gen_bindings.py reads these
// declarations and writes the Luau table `native` and its editor definitions). Plain C functions with simple parameter types, so
// that a signature can be described in one place; they are called in-process, nothing is exported from the executable.
#define DNH_INTEROP_API extern "C"
