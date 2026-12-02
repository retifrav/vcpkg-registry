cmake_minimum_required(VERSION 3.28)

set(POLYCLIPPING_VERSION "0.0.0" CACHE STRING "Project version")

project("polyclipping"
    DESCRIPTION "Polygon and line clipping and offsetting library (Clipper)"
    VERSION ${POLYCLIPPING_VERSION}
    LANGUAGES CXX
)

include(GNUInstallDirs)

set(CMAKE_DEBUG_POSTFIX "d" CACHE STRING "Filename postfix for libraries under DEBUG configuration")

add_library(${PROJECT_NAME})

set(sources
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/clipper.cpp
)
set(public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/clipper.hpp
)

target_sources(${PROJECT_NAME}
    PRIVATE
        ${sources}
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/cpp>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set_target_properties(${PROJECT_NAME} PROPERTIES PUBLIC_HEADER "${public_headers}")

set(PROJECT_NAMESPACE_FOR_PACKAGE "${PROJECT_NAME}")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")
