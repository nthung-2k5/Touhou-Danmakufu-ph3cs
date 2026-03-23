function(target_optimize_binary TARGET_NAME)
    if (CMAKE_BUILD_TYPE STREQUAL "Debug")
        return()
    endif()

    # 1. COMPILER-SPECIFIC PREPARATION
    if(MSVC)
        # /Gy: Function-level linking
        # /Gw: Optimize global data
        target_compile_options(${TARGET_NAME} PRIVATE /Gy /Gw)
    else()
        # GCC/Clang equivalents
        target_compile_options(${TARGET_NAME} PRIVATE -ffunction-sections -fdata-sections)
    endif()

    # 2. LINK-TIME OPTIMIZATION (LTO / IPO)
    # This works for both MSVC (/GL) and GCC/Clang (-flto) automatically
    include(CheckIPOSupported)
    check_ipo_supported(RESULT lto_supported OUTPUT lto_error)
    if(lto_supported)
        set_target_properties(${TARGET_NAME} PROPERTIES INTERPROCEDURAL_OPTIMIZATION ON)
    endif()

    # 3. LINKER-SPECIFIC STRIPPING
    get_target_property(target_type ${TARGET_NAME} TYPE)
    if(target_type STREQUAL "EXECUTABLE" OR target_type STREQUAL "SHARED_LIBRARY")
        if(MSVC)
            # /OPT:REF: Remove unused code/data
            # /OPT:ICF: Fold identical functions together
            target_link_options(${TARGET_NAME} PRIVATE /OPT:REF /OPT:ICF)
        else()
            target_link_options(${TARGET_NAME} PRIVATE -Wl,--gc-sections)
        endif()
    endif()
endfunction()