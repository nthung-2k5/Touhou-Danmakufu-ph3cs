# Bullet programs (docs: "Bullet program language - specification"): the compiler of `.bullet` files, the program library and
# the interpreter that runs them over columns of bullet state. It depends on the standard library only, so the engine and the
# native unit tests link it directly.
add_library(DnhBulletProgram STATIC
    BulletMath.cpp
    Compiler.cpp
    Library.cpp
    Movement.cpp
    Parser.cpp
    Program.cpp
    Vm.cpp
)

target_sources(DnhBulletProgram PUBLIC
    include/BulletProgram/BulletMath.hpp
    include/BulletProgram/Compiler.hpp
    include/BulletProgram/Library.hpp
    include/BulletProgram/Movement.hpp
    include/BulletProgram/Program.hpp
    include/BulletProgram/Random.hpp
    include/BulletProgram/Vm.hpp
)

target_include_directories(DnhBulletProgram PUBLIC include PRIVATE .)
target_compile_features(DnhBulletProgram PUBLIC cxx_std_23)

# Programs must give the same bits on every platform: no fused multiply-add, no reassociation, no fast-math anywhere in the
# library (the arithmetic of the interpreter, the math library and the movement step).
if(MSVC)
    target_compile_options(DnhBulletProgram PRIVATE /fp:precise)
else()
    target_compile_options(DnhBulletProgram PRIVATE -ffp-contract=off -fno-fast-math)
endif()

target_optimize_binary(DnhBulletProgram)
