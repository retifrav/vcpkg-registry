# without loading vcpkg's toolchain first, the Release compiler and linker flags edited below
# won't get populated, and to load the vcpkg's toolchain we need to know path to vcpkg registry
include(${CMAKE_CURRENT_LIST_DIR}/_set-vcpkg-registry-path.cmake)
set_vcpkg_registry_path() # should set `VCPKG_TOOL_PARENT_PATH`
include("${VCPKG_TOOL_PARENT_PATH}/scripts/toolchains/windows.cmake")
unset(VCPKG_TOOL_PARENT_PATH) # just in case

# vcpkg's toolchain hardcodes `/Z7` into the Release compiler flags, so it can't be controlled
# with a compiler switch/flag, and the only way is to hack it out with an axe
foreach(lang IN ITEMS C CXX)
    string(REPLACE "/Z7" "" _flags_without_debug "${CMAKE_${lang}_FLAGS_RELEASE}")
    # it is important to apply FORCE here, because this variable is CACHE
    # and it has been already set in the toolchain above
    set(CMAKE_${lang}_FLAGS_RELEASE "${_flags_without_debug}" CACHE STRING "" FORCE)
endforeach()

# the same toolchain also passes `/DEBUG` to the Release linker, which makes it write
# a PDB for every DLL and executable a port builds (static libraries don't get `/DEBUG`).
# The RegEx matches the whole flag only, so a `/DEBUG:FULL` from `VCPKG_LINKER_FLAGS_RELEASE`
# stays as it is
foreach(linker IN ITEMS EXE SHARED MODULE)
    string(REGEX REPLACE "(^| )/DEBUG( |$)" "\\1"
        _flags_without_debug
        "${CMAKE_${linker}_LINKER_FLAGS_RELEASE}"
    )
    # FORCE for the same reason as above
    set(CMAKE_${linker}_LINKER_FLAGS_RELEASE "${_flags_without_debug}" CACHE STRING "" FORCE)
endforeach()

unset(_flags_without_debug) # just in case
