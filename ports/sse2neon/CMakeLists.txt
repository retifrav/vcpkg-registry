cmake_minimum_required(VERSION 3.28)

set(SSE2NEON_VERSION "0.0.0" CACHE STRING "Project version")

project("sse2neon"
    DESCRIPTION "Translator from Intel SSE intrinsics to Arm/AArch64 NEON"
    VERSION ${SSE2NEON_VERSION}
)

include(GNUInstallDirs)

add_library(${PROJECT_NAME} INTERFACE)

set(public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/sse2neon.h
)

target_include_directories(${PROJECT_NAME}
    INTERFACE
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set_target_properties(${PROJECT_NAME} PROPERTIES PUBLIC_HEADER "${public_headers}")

set(PROJECT_NAMESPACE_FOR_PACKAGE "${PROJECT_NAME}")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")
