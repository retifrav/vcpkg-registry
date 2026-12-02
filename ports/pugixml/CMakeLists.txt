cmake_minimum_required(VERSION 3.28)

set(PUGIXML_VERSION "0.0.0" CACHE STRING "Project version")

project("pugixml"
    DESCRIPTION "Light-weight, simple and fast XML parser with XPath support"
    VERSION ${PUGIXML_VERSION}
    LANGUAGES CXX
)

include(GNUInstallDirs)

set(CMAKE_DEBUG_POSTFIX "d" CACHE STRING "Filename postfix for libraries under DEBUG configuration")

add_library(${PROJECT_NAME})

set(sources
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pugixml.cpp
)
set(public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pugiconfig.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pugixml.hpp
)

target_sources(${PROJECT_NAME}
    PRIVATE
        ${sources}
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# with C++17 the library also gets the std::string_view overloads,
# which consumers that are built with C++17 or newer will call
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_17)

# the same as upstream does it, symbols are exported when building a shared library,
# consumers do not get a dllimport
if(BUILD_SHARED_LIBS)
    if(MSVC)
        target_compile_definitions(${PROJECT_NAME}
            PRIVATE
                "PUGIXML_API=__declspec(dllexport)"
        )
    else()
        target_compile_definitions(${PROJECT_NAME}
            PRIVATE
                "PUGIXML_API=__attribute__((visibility(\"default\")))"
        )
    endif()
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES PUBLIC_HEADER "${public_headers}")

set(PROJECT_NAMESPACE_FOR_PACKAGE "${PROJECT_NAME}")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")
