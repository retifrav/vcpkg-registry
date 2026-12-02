cmake_minimum_required(VERSION 3.28)

set(POLY2TRI_VERSION "0.0.0" CACHE STRING "Project version")

project("poly2tri"
    DESCRIPTION "2D constrained Delaunay triangulation library"
    VERSION ${POLY2TRI_VERSION}
    LANGUAGES CXX
)

include(GNUInstallDirs)

set(CMAKE_DEBUG_POSTFIX "d" CACHE STRING "Filename postfix for libraries under DEBUG configuration")

add_library(${PROJECT_NAME})

# the same wildcards as in upstream's own CMakeLists.txt
file(GLOB sources
    ${CMAKE_CURRENT_SOURCE_DIR}/poly2tri/common/*.cc
    ${CMAKE_CURRENT_SOURCE_DIR}/poly2tri/sweep/*.cc
)

target_sources(${PROJECT_NAME}
    PRIVATE
        ${sources}
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# upstream builds with C++14
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_14)

# the same as upstream does it, see poly2tri/common/dll_symbol.h
if(BUILD_SHARED_LIBS)
    target_compile_definitions(${PROJECT_NAME}
        PRIVATE
            P2T_SHARED_EXPORTS
    )
else()
    target_compile_definitions(${PROJECT_NAME}
        PUBLIC
            P2T_STATIC_EXPORTS
    )
endif()

set(PROJECT_NAMESPACE_FOR_PACKAGE "${PROJECT_NAME}")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")

# the headers include each other by relative paths between poly2tri/, poly2tri/common/
# and poly2tri/sweep/, which PUBLIC_HEADER would flatten
install(
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/poly2tri"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    FILES_MATCHING PATTERN "*.h"
)
