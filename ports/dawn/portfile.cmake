# it might actually build as a SHARED library in newer versions
vcpkg_check_linkage(ONLY_STATIC_LIBRARY)

# Dawn is not built for Emscripten, where WebGPU is provided by the browser, so there only tint is built
set(SKIP_BUILDING_DAWN OFF)
if("skip-building-dawn" IN_LIST FEATURES OR VCPKG_TARGET_IS_EMSCRIPTEN)
    set(SKIP_BUILDING_DAWN ON)
endif()

# without these Dawn still builds, but then fails to link in the consuming project
# or fails at runtime, see the feature requirements in _notes.md
if(NOT SKIP_BUILDING_DAWN)
    set(DAWN_REQUIRED_FEATURES "wgsl-reader")
    if("spv-reader" IN_LIST FEATURES)
        list(APPEND DAWN_REQUIRED_FEATURES "wgsl-writer")
    endif()
    if("vulkan" IN_LIST FEATURES)
        list(APPEND DAWN_REQUIRED_FEATURES "spv-writer")
    endif()
    if(VCPKG_TARGET_IS_WINDOWS) # D3D11 and D3D12 backends
        list(APPEND DAWN_REQUIRED_FEATURES "hlsl-writer")
    endif()
    if(VCPKG_TARGET_IS_OSX OR VCPKG_TARGET_IS_IOS) # Metal backend
        list(APPEND DAWN_REQUIRED_FEATURES "msl-writer")
    endif()
    set(DAWN_MISSING_FEATURES "")
    foreach(DAWN_FEATURE IN LISTS DAWN_REQUIRED_FEATURES)
        if(NOT DAWN_FEATURE IN_LIST FEATURES)
            list(APPEND DAWN_MISSING_FEATURES "${DAWN_FEATURE}")
        endif()
    endforeach()
    if(DAWN_MISSING_FEATURES)
        list(JOIN DAWN_MISSING_FEATURES ", " DAWN_MISSING_FEATURES)
        message(
            FATAL_ERROR
                "Building Dawn with this set of features and for this target also requires "
                "the following features: ${DAWN_MISSING_FEATURES}. Either add those, "
                "or add the `skip-building-dawn` feature to build only tint"
        )
    endif()
endif()

vcpkg_from_git(
    OUT_SOURCE_PATH SOURCE_PATH
    URL https://dawn.googlesource.com/dawn
    REF afd3d886e5dca11c148021ea7ccf0f221c3abb2e # chromium/7802
    PATCHES
        001-dependencies-discovery-and-installation.patch
        #002-string-view-type.patch # if Abseil was built with C++ standard lower than C++17
        003-missing-includes.patch
        004-gcc-build-fixes.patch
)

# do not vendor 3rd-party dependencies
file(RENAME
    "${SOURCE_PATH}/third_party"
    "${SOURCE_PATH}/third_party_will_be_deleted"
)
file(MAKE_DIRECTORY "${SOURCE_PATH}/third_party")
file(COPY_FILE
    "${SOURCE_PATH}/third_party_will_be_deleted/CopyWindowsSDKDLL.cmake"
    "${SOURCE_PATH}/third_party/CopyWindowsSDKDLL.cmake"
)
file(REMOVE_RECURSE
    "${SOURCE_PATH}/third_party_will_be_deleted"
)

file(COPY "${CMAKE_CURRENT_LIST_DIR}/FindD3D12.cmake" DESTINATION "${SOURCE_PATH}/src/cmake")

vcpkg_find_acquire_program(PYTHON3)
x_vcpkg_get_python_packages(
    PYTHON_VERSION "3"
    PYTHON_EXECUTABLE ${PYTHON3}
    PACKAGES Jinja2 MarkupSafe
    OUT_PYTHON_VAR "PYTHON_VENV"
)

vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS
    FEATURES
        glfw DAWN_USE_GLFW
        vulkan DAWN_ENABLE_VULKAN
        #
        spv-reader  TINT_BUILD_SPV_READER
        spv-writer  TINT_BUILD_SPV_WRITER
        wgsl-reader TINT_BUILD_WGSL_READER
        wgsl-writer TINT_BUILD_WGSL_WRITER
        glsl-writer TINT_BUILD_GLSL_WRITER
        hlsl-writer TINT_BUILD_HLSL_WRITER
        msl-writer  TINT_BUILD_MSL_WRITER
)

# does not actually export targets and also installs headers into clearly incorrect path,
# so we are not using it (and probably no one does, as it simply does not produce a working package),
# and it is actually patched out in the project too
set(USING_DEFAULT_TINT_INSTALLATION 0)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        ${FEATURE_OPTIONS}
        # the one with Jinja2, which the generator needs; otherwise CMake might find a different Python first
        "-DPython3_EXECUTABLE=${PYTHON_VENV}"
        -DDAWN_VERSION=${VERSION}
        -DSKIP_BUILDING_DAWN=${SKIP_BUILDING_DAWN}
        -DDAWN_BUILD_MONOLITHIC_LIBRARY=OFF # the patched installation exports individual Dawn and tint targets
        -DDAWN_BUILD_SAMPLES=0
        -DDAWN_BUILD_TESTS=0
        -DDAWN_ENABLE_DESKTOP_GL=0 # OpenGL backend is not supported by this port (yet)
        -DDAWN_ENABLE_OPENGLES=0
        -DDAWN_FETCH_DEPENDENCIES=0
        -DTINT_BUILD_CMD_TOOLS=0
        -DTINT_BUILD_FUZZERS=0
        -DTINT_BUILD_GLSL_VALIDATOR=0 # might need to be a feature
        -DTINT_BUILD_IR_BINARY=0 # do we need this one? Because apparently now it absolutely requires protobuf, which we didn't(?) need before
        -DTINT_BUILD_TESTS=0
        -DTINT_ENABLE_INSTALL=${USING_DEFAULT_TINT_INSTALLATION}
    MAYBE_UNUSED_VARIABLES
        DAWN_FETCH_DEPENDENCIES
)

vcpkg_cmake_install()

vcpkg_cmake_config_fixup(
    PACKAGE_NAME "Dawn"
    CONFIG_PATH "share/Dawn"
)

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug/include"
    "${CURRENT_PACKAGES_DIR}/debug/share"
)

# isn't used now, but we might need it in future (when Google will fix their project),
# and then we should not forget to remove our own installation of these headers
#if(USING_DEFAULT_TINT_INSTALLATION)
#   file(RENAME
#       "${CURRENT_PACKAGES_DIR}/include/tint"
#       "${CURRENT_PACKAGES_DIR}/include/tint-tmp"
#   )
#   file(RENAME
#       "${CURRENT_PACKAGES_DIR}/include/src/tint"
#       "${CURRENT_PACKAGES_DIR}/include/tint"
#   )
#   file(COPY_FILE
#       "${CURRENT_PACKAGES_DIR}/include/tint-tmp/tint.h"
#       "${CURRENT_PACKAGES_DIR}/include/tint/tint.h"
#   )
#   file(REMOVE_RECURSE
#       "${CURRENT_PACKAGES_DIR}/include/src"
#       "${CURRENT_PACKAGES_DIR}/include/tint-tmp"
#   )
#endif()

# fixing include paths in the tint headers from our installation
file(GLOB_RECURSE TINT_HEADERS
    "${CURRENT_PACKAGES_DIR}/include/tint/*.h"
)
foreach(TINT_HEADER IN ITEMS ${TINT_HEADERS})
    vcpkg_replace_string(
        ${TINT_HEADER}
            [=[#include "src/tint/]=]
            [=[#include "tint/]=]
        IGNORE_UNCHANGED
    )
endforeach()
# the patched installation puts these from `src/utils/` into `include/dawn/utils/`
foreach(TINT_HEADER IN ITEMS "utils/macros/compiler.h" "utils/result.h")
    vcpkg_replace_string(
        "${CURRENT_PACKAGES_DIR}/include/tint/${TINT_HEADER}"
            [=[#include "src/utils/compiler.h"]=]
            [=[#include "dawn/utils/compiler.h"]=]
    )
endforeach()

file(
    INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
