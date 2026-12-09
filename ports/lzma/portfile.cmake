# xz (XZ Utils) names its library lzma too, so both ports install lib/liblzma.a
# (lzma.lib on Windows) and the same files of the shared and Debug variants.
# The xz port needs to have this check too
if(EXISTS "${CURRENT_INSTALLED_DIR}/share/xz/copyright")
    message(
        FATAL_ERROR
            "Can't build LZMA SDK when xz is already installed, as both install their library as lzma. "
            "You need to remove xz before installing lzma."
    )
endif()

# the sources have no symbol export annotations, and upstream's own DLL (C/Util/LzmaLib)
# exports only LzmaCompress() and LzmaUncompress() (C/Util/LzmaLib/LzmaLib.def),
# so a DLL would hide the rest of the installed API
if(VCPKG_TARGET_IS_WINDOWS)
    vcpkg_check_linkage(ONLY_STATIC_LIBRARY)
endif()

# 7-Zip repository, which has the LZMA SDK files and more (only the SDK files are built)
vcpkg_from_git(
    OUT_SOURCE_PATH SOURCE_PATH
    URL git@github.com:ip7z/7zip.git
    REF d3296e39e1f1f92c7b41c0c3848e65640428d42d # 26.06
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
        -DLZMA_VERSION=${VERSION}
)

vcpkg_cmake_install()

vcpkg_cmake_config_fixup()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")

vcpkg_install_copyright(FILE_LIST "${CMAKE_CURRENT_LIST_DIR}/copyright")
