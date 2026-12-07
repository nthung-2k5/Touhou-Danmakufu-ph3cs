# vcpkg's x64-linux triplet, under the same name so that it replaces the built-in one, with one change: every dependency
# is compiled with a section per function and per variable, so that the linker's --gc-sections can drop the parts of a
# library the engine never calls, not only whole object files. MSVC (/Gy) and Apple's linker (dead stripping per symbol)
# do this already. MinGW gains nothing from it: GNU ld keeps every function's unwind entry (KEEP(*(.pdata*)) in its
# default linker script), and with it the function, so it can only drop whole object files there.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)

set(VCPKG_CMAKE_SYSTEM_NAME Linux)

# The trailing space: some ports (opus) append their own flags with no space in front.
set(VCPKG_C_FLAGS "-ffunction-sections -fdata-sections ")
set(VCPKG_CXX_FLAGS "-ffunction-sections -fdata-sections ")
