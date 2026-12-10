function(target_optimize_binary TARGET_NAME)
    if (CMAKE_BUILD_TYPE STREQUAL "Debug")
        return()
    endif()

    if(MSVC)
        target_compile_options(${TARGET_NAME} PRIVATE /Gy /Gw)
    else()
        target_compile_options(${TARGET_NAME} PRIVATE -ffunction-sections -fdata-sections)
    endif()

    # No LTO with GCC's MinGW: its LTO on COFF/PE does not merge the COMDAT copies of constrained C++20/23 destructors
    # (std::expected's) that several translation units emit, and the link fails with "multiple definition of
    # std::expected<...>::~expected()". LLVM-MinGW's clang and lld have no such trouble.
    include(CheckIPOSupported)
    check_ipo_supported(RESULT lto_supported OUTPUT lto_error)
    if(lto_supported AND NOT (MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU"))
        set_target_properties(${TARGET_NAME} PROPERTIES INTERPROCEDURAL_OPTIMIZATION ON)
    endif()

    get_target_property(target_type ${TARGET_NAME} TYPE)
    if(target_type STREQUAL "EXECUTABLE" OR target_type STREQUAL "SHARED_LIBRARY")
        # Drop the code nothing calls, and leave the symbol table out of the file: a crash is debugged on a Debug build (MSVC
        # keeps its symbols in a separate .pdb anyway). On MinGW the symbol table was a third of the executable.
        if(MSVC)
            target_link_options(${TARGET_NAME} PRIVATE /OPT:REF /OPT:ICF)
        elseif(APPLE)
            target_link_options(${TARGET_NAME} PRIVATE -Wl,-dead_strip -Wl,-S -Wl,-x)
        else()
            target_link_options(${TARGET_NAME} PRIVATE -Wl,--gc-sections -s)
        endif()
    endif()
endfunction()