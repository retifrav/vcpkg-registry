cmake_minimum_required(VERSION 3.28)

set(UTF8CPP_VERSION "0.0.0" CACHE STRING "Project version")

project("utf8cpp"
    DESCRIPTION "UTF-8 with C++ in a portable way"
    VERSION ${UTF8CPP_VERSION}
)

include(GNUInstallDirs)

add_library(${PROJECT_NAME} INTERFACE)

set(public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/source/utf8.h
)

target_include_directories(${PROJECT_NAME}
    INTERFACE
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/source>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set_target_properties(${PROJECT_NAME} PROPERTIES PUBLIC_HEADER "${public_headers}")

set(PROJECT_NAMESPACE_FOR_PACKAGE "${PROJECT_NAME}")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")

# utf8.h includes the headers from utf8/ subfolder, which PUBLIC_HEADER would flatten
install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/source/utf8"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/${PROJECT_NAME}"
)
