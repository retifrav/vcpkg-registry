cmake_minimum_required(VERSION 3.28)

set(FAST_FLOAT_VERSION "0.0.0" CACHE STRING "Project version")

# upstream's own package name, find_package(FastFloat)
project("FastFloat"
    DESCRIPTION "Fast and exact implementation of the C++ from_chars functions for number types"
    VERSION ${FAST_FLOAT_VERSION}
)

include(GNUInstallDirs)

# upstream's own target name, exported as FastFloat::fast_float
add_library(fast_float INTERFACE)

set(public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fast_float/ascii_number.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fast_float/bigint.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fast_float/constexpr_feature_detect.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fast_float/decimal_to_binary.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fast_float/digit_comparison.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fast_float/fast_float.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fast_float/fast_table.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fast_float/float_common.h
    ${CMAKE_CURRENT_SOURCE_DIR}/include/fast_float/parse_number.h
)

target_include_directories(fast_float
    INTERFACE
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_compile_features(fast_float INTERFACE cxx_std_11)

set_target_properties(fast_float PROPERTIES PUBLIC_HEADER "${public_headers}")

set(PROJECT_TARGETS_TO_INSTALL fast_float)
# upstream's own header path is fast_float/fast_float.h
set(PROJECT_INCLUDES_NAME_FOR_PACKAGE "fast_float")
# upstream's own namespace
set(PROJECT_NAMESPACE_FOR_PACKAGE "FastFloat")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")
