# upstream can build only the C API as a SHARED library (spirv-cross-c-shared, a single library
# with everything in it), while the C++ API and the separate libraries are always STATIC
vcpkg_check_linkage(ONLY_STATIC_LIBRARY)

vcpkg_from_git(
    OUT_SOURCE_PATH SOURCE_PATH
    URL git@github.com:KhronosGroup/SPIRV-Cross.git
    REF f11ba9f0b21ba8fc15153d50a2a1ae31ab1cf8f7 # vulkan-sdk-1.4.363.0
    PATCHES
        001-dependencies-and-installation.patch
)

# do not vendor 3rd-party dependencies (these come from SPIRV-Headers)
file(REMOVE
    "${SOURCE_PATH}/GLSL.std.450.h"
    "${SOURCE_PATH}/NonSemanticShaderDebugInfo100.h"
    "${SOURCE_PATH}/spirv.h"
    "${SOURCE_PATH}/spirv.hpp"
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DSPIRV_CROSS_STATIC=1
        -DSPIRV_CROSS_SHARED=0
        -DSPIRV_CROSS_ENABLE_CPP=0
        -DSPIRV_CROSS_ENABLE_REFLECT=0
        -DSPIRV_CROSS_EXCEPTIONS_TO_ASSERTIONS=0
        -DSPIRV_CROSS_ENABLE_TESTS=0
        -DSPIRV_CROSS_CLI=0
        # otherwise `git describe` runs in the buildtrees folder, which is not a Git repository
        # of SPIRV-Cross, but often is inside the vcpkg one, and then that is what the library
        # reports as its revision (`spvc_get_commit_revision_and_timestamp()` in the C API)
        -DCMAKE_DISABLE_FIND_PACKAGE_Git=1
)

vcpkg_cmake_install()

foreach(COMPONENT core c glsl hlsl msl util) # cpp reflect
    vcpkg_cmake_config_fixup(
        PACKAGE_NAME "spirv_cross_${COMPONENT}"
        CONFIG_PATH "share/spirv_cross_${COMPONENT}/cmake"
    )
endforeach()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")

file(
    INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)

vcpkg_install_copyright(FILE_LIST
    "${SOURCE_PATH}/LICENSE" # Apache-2.0
    "${SOURCE_PATH}/LICENSES/MIT.txt"
)
