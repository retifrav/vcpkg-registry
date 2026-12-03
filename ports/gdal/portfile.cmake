vcpkg_from_git(
    OUT_SOURCE_PATH SOURCE_PATH
    URL git@github.com:OSGeo/gdal.git
    REF c8b4c45fca87d3e6fbf80e7a7898b8a661ad0edc
    PATCHES
        001-dependencies-and-installation.patch
)

# do not vendor 3rd-party dependencies
file(REMOVE_RECURSE
    "${SOURCE_PATH}/frmts/gtiff/libgeotiff"
    "${SOURCE_PATH}/frmts/gtiff/libtiff"
    "${SOURCE_PATH}/frmts/jpeg/libjpeg"
    "${SOURCE_PATH}/frmts/png/libpng"
    "${SOURCE_PATH}/ogr/ogrsf_frmts/geojson/libjson"
    "${SOURCE_PATH}/third_party/fast_float"
    "${SOURCE_PATH}/third_party/libdivide"
)
# the vendored zlib goes too, except for its contrib/infback9 (Deflate64),
# which is a modified copy and so cannot be replaced with the original
file(GLOB VENDORED_ZLIB "${SOURCE_PATH}/frmts/zlib/*")
list(REMOVE_ITEM VENDORED_ZLIB "${SOURCE_PATH}/frmts/zlib/contrib")
file(REMOVE_RECURSE ${VENDORED_ZLIB})
file(REMOVE
    "${SOURCE_PATH}/cmake/modules/packages/FindCURL.cmake"
    "${SOURCE_PATH}/cmake/modules/packages/FindDeflate.cmake"
    "${SOURCE_PATH}/cmake/modules/packages/FindGeoTIFF.cmake"
    "${SOURCE_PATH}/cmake/modules/packages/FindPROJ.cmake"
    "${SOURCE_PATH}/cmake/modules/packages/FindSQLite3.cmake"
    "${SOURCE_PATH}/cmake/modules/packages/FindWebP.cmake"
    "${SOURCE_PATH}/cmake/modules/packages/FindZSTD.cmake"
    "${SOURCE_PATH}/gcore/sse2neon.h"
)

string(COMPARE EQUAL "${VCPKG_LIBRARY_LINKAGE}" "static" GDAL_STATIC)
#string(COMPARE EQUAL "${VCPKG_LIBRARY_LINKAGE}" "dynamic" GDAL_SHARED)

# vcpkg_find_acquire_program(PYTHON3)
# # if we want this Python to be available in the PATH
# # get_filename_component(PYTHON_DIR ${PYTHON3} DIRECTORY)
# # vcpkg_add_to_path("${PYTHON_DIR}") # you might want to PREPEND it
# #
# x_vcpkg_get_python_packages(
#     PYTHON_VERSION "3"
#     PYTHON_EXECUTABLE ${PYTHON3}
#     PACKAGES numpy
#     OUT_PYTHON_VAR "PYTHON_VENV"
# )
# # in case of venv we want that one to be available in the PATH
# get_filename_component(PYTHON_VENV_DIR ${PYTHON_VENV} DIRECTORY)
# vcpkg_add_to_path("${PYTHON_VENV_DIR}") # you might want to PREPEND it
# #message(STATUS "PYTHON_VENV: ${PYTHON_VENV}")

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        # an empty value, so no Bash completion scripts get installed
        # (they are for the tools, which are not built)
        -DBASH_COMPLETIONS_DIR=
        -DBUILD_APPS=0
        -DBUILD_CSHARP_BINDINGS=0
        -DBUILD_DOCS=0
        -DBUILD_JAVA_BINDINGS=0
        -DBUILD_PYTHON_BINDINGS=0
        -DBUILD_TESTING=0
        -DENABLE_GNM=0
        -DENABLE_PAM=0
        -DGDAL_BUILD_OPTIONAL_DRIVERS=0
        -DGDAL_ENABLE_DRIVER_JPEG=1
        -DGDAL_ENABLE_DRIVER_PNG=1
        -DGDAL_ENABLE_DRIVER_VRT=1
        -DGDAL_ENABLE_PLUGINS=0
        -DGDAL_ENABLE_PLUGINS_NO_DEPS=0
        # with 0 a dependency is used only if it is enabled here with its own GDAL_USE_*=1,
        # and with 1 (which is the default) so is everything that happens to be found
        # on the build host, including what future GDAL versions will start looking for
        -DGDAL_USE_EXTERNAL_LIBS=0
        -DGDAL_USE_INTERNAL_LIBS=OFF # not 0 like the others, as it is checked against the allowed values ON, OFF and WHEN_NO_EXTERNAL
        -DGDAL_USE_GEOTIFF=1
        -DGDAL_USE_JPEG=1
        -DGDAL_USE_JSONC=1
        -DGDAL_USE_PNG=1
        -DGDAL_USE_TIFF=1
        -DGDAL_USE_ZLIB=1
        -DZLIB_IS_STATIC=${GDAL_STATIC}
        -DOGR_BUILD_OPTIONAL_DRIVERS=0
    MAYBE_UNUSED_VARIABLES
        # the bindings are considered only when GDAL is built as a shared library
        BUILD_CSHARP_BINDINGS
        BUILD_JAVA_BINDINGS
)

vcpkg_cmake_install()

vcpkg_cmake_config_fixup(
    CONFIG_PATH "lib/cmake/${PORT}"
)

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug/include"
    "${CURRENT_PACKAGES_DIR}/debug/share"
)

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.TXT")
