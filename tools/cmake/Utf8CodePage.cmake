# dnh_utf8_code_page(<executable>)
# Makes UTF-8 the program's ANSI code page on Windows (10 version 1903 and later), through its application manifest. The engine's
# strings are UTF-8, but std::filesystem::path and the C runtime read narrow strings in the ANSI code page: without this, a file
# name with letters that the system's code page lacks (Japanese on a Western system) is not found, and path::string() throws.
# Every executable that uses Core/Path needs it.
set(DNH_UTF8_MANIFEST "${CMAKE_CURRENT_LIST_DIR}/Utf8CodePage.manifest")

function(dnh_utf8_code_page target)
    if(NOT WIN32)
        return()
    endif()

    if(MSVC)
        target_sources(${target} PRIVATE "${DNH_UTF8_MANIFEST}") # merged with the manifest the linker makes
    else()
        # 1: the manifest of an executable, 24: RT_MANIFEST
        set(resource "${CMAKE_CURRENT_BINARY_DIR}/generated/${target}Manifest.rc")
        file(CONFIGURE OUTPUT "${resource}" CONTENT "1 24 \"@DNH_UTF8_MANIFEST@\"\n" @ONLY)
        set_source_files_properties("${resource}" PROPERTIES OBJECT_DEPENDS "${DNH_UTF8_MANIFEST}")
        target_sources(${target} PRIVATE "${resource}")
    endif()
endfunction()
