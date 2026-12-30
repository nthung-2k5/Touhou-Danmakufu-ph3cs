# Bullet programs (docs: "Bullet program language - specification"): the compiler of `.bullet` files, the program library and
# the interpreter that runs them over columns of bullet state. It depends on the standard library only, so the engine and the
# native unit tests link it directly.
add_library(DnhBulletProgram STATIC
    danmakufu/bullet/BulletMath.cpp
    danmakufu/bullet/Compiler.cpp
    danmakufu/bullet/Library.cpp
    danmakufu/bullet/Movement.cpp
    danmakufu/bullet/Parser.cpp
    danmakufu/bullet/Program.cpp
    danmakufu/bullet/Vm.cpp
)

target_sources(DnhBulletProgram PUBLIC
    danmakufu/bullet/BulletMath.hpp
    danmakufu/bullet/Compiler.hpp
    danmakufu/bullet/Library.hpp
    danmakufu/bullet/Movement.hpp
    danmakufu/bullet/Program.hpp
    danmakufu/bullet/Random.hpp
    danmakufu/bullet/Vm.hpp
)

target_include_directories(DnhBulletProgram PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}") # src/: every include of ours starts at danmakufu/
target_compile_features(DnhBulletProgram PUBLIC cxx_std_23)

# Programs must give the same bits on every platform: no fused multiply-add, no reassociation, no fast-math anywhere in the
# library (the arithmetic of the interpreter, the math library and the movement step).
if(MSVC)
    target_compile_options(DnhBulletProgram PRIVATE /fp:precise)
else()
    target_compile_options(DnhBulletProgram PRIVATE -ffp-contract=off -fno-fast-math)
endif()

target_optimize_binary(DnhBulletProgram)
