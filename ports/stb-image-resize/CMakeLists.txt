cmake_minimum_required(VERSION 3.28)

set(STB_IMAGE_RESIZE_VERSION "0.0.0" CACHE STRING "Project version")

project("stb-image-resize"
    DESCRIPTION "Single-file image resizing library for C/C++"
    VERSION ${STB_IMAGE_RESIZE_VERSION}
)

include(GNUInstallDirs)

# exported as stb::image-resize, see _notes.md
add_library(image-resize INTERFACE)

set(public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/stb_image_resize2.h
)

target_include_directories(image-resize
    INTERFACE
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set_target_properties(image-resize PROPERTIES PUBLIC_HEADER "${public_headers}")

set(PROJECT_TARGETS_TO_INSTALL image-resize)
# the header used to be a part of stb, so it stays where it was
set(PROJECT_INCLUDES_NAME_FOR_PACKAGE "stb")
set(PROJECT_NAMESPACE_FOR_PACKAGE "stb")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")
