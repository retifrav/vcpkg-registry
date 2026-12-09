# it's a header-only library
set(VCPKG_BUILD_TYPE release)

vcpkg_from_git(
    OUT_SOURCE_PATH SOURCE_PATH
    URL git@github.com:fastfloat/fast_float.git
    REF 7b546290044a3ad1f44ca7a36f42356048cc4f57
)

file(COPY
    "${CMAKE_CURRENT_LIST_DIR}/CMakeLists.txt"
    DESTINATION "${SOURCE_PATH}"
)
file(COPY
    "${CURRENT_HOST_INSTALLED_DIR}/share/decovar-vcpkg-cmake/common/Config.cmake.in"
    DESTINATION "${SOURCE_PATH}"
)
file(COPY
    "${CURRENT_HOST_INSTALLED_DIR}/share/decovar-vcpkg-cmake/common/Installing.cmake"
    DESTINATION "${SOURCE_PATH}"
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DFAST_FLOAT_VERSION=${VERSION}
)

vcpkg_cmake_install()

# the package is upstream's FastFloat, not the port name, and the common Installing.cmake
# puts the config into a folder named like the package in lower case
vcpkg_cmake_config_fixup(
    PACKAGE_NAME "fastfloat"
)

vcpkg_install_copyright(
    FILE_LIST
        "${SOURCE_PATH}/LICENSE-APACHE"
        "${SOURCE_PATH}/LICENSE-BOOST"
        "${SOURCE_PATH}/LICENSE-MIT"
)
