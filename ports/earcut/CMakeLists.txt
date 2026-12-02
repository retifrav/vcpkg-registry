cmake_minimum_required(VERSION 3.28)

set(EARCUT_VERSION "0.0.0" CACHE STRING "Project version")

project("earcut"
    DESCRIPTION "Fast, header-only polygon triangulation"
    VERSION ${EARCUT_VERSION}
)

include(GNUInstallDirs)

add_library(${PROJECT_NAME} INTERFACE)

set(public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/include/mapbox/earcut.hpp
)

target_include_directories(${PROJECT_NAME}
    INTERFACE
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# std::make_unique
target_compile_features(${PROJECT_NAME} INTERFACE cxx_std_14)

set_target_properties(${PROJECT_NAME} PROPERTIES PUBLIC_HEADER "${public_headers}")

# upstream's own header path is mapbox/earcut.hpp, and the target is exported
# as mapbox::earcut, see _notes.md
set(PROJECT_INCLUDES_NAME_FOR_PACKAGE "mapbox")
set(PROJECT_NAMESPACE_FOR_PACKAGE "mapbox")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")
