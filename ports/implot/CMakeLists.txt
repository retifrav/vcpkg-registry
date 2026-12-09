cmake_minimum_required(VERSION 3.28)

set(IMPLOT_VERSION "0.0.0" CACHE STRING "Project version")

project("implot"
    VERSION "${IMPLOT_VERSION}"
)

include(GNUInstallDirs)

option(WITH_INTERNAL "Using internal header(s)" 0)

set(REQUIRED_CPP_STANDARD 11 CACHE STRING "Required C++ standard")
if(DEFINED CMAKE_CXX_STANDARD)
    if(CMAKE_CXX_STANDARD LESS ${REQUIRED_CPP_STANDARD})
        message(FATAL_ERROR "This project requires at least C++${REQUIRED_CPP_STANDARD}")
    endif()
else()
    set(CMAKE_CXX_STANDARD ${REQUIRED_CPP_STANDARD})
endif()
set(CMAKE_CXX_STANDARD_REQUIRED YES)
if(NOT DEFINED CMAKE_CXX_EXTENSIONS)
    set(CMAKE_CXX_EXTENSIONS NO)
endif()

set(CMAKE_DEBUG_POSTFIX "d" CACHE STRING "Filename postfix for libraries under DEBUG configuration")

add_library(${PROJECT_NAME})

set(sources
    implot.cpp
    implot_items.cpp
    implot_demo.cpp
)
set(public_headers
    implot.h
)

if(WITH_INTERNAL)
    list(APPEND public_headers
        implot_internal.h
    )
endif()

target_sources(${PROJECT_NAME}
    PRIVATE
        ${sources}
        #${public_headers}
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        # where the library itself will look for its internal headers
        ${CMAKE_CURRENT_SOURCE_DIR}
    PUBLIC
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# they say in their README that it is "HIGHLY" recommended to uncomment
# `#define ImDrawIdx unsigned int` in Dear ImGui's `imconfig.h`,
# but doing so (adding `dearimgui` port feature `indices-x32`)
# results in the application crash, while without it everything works fine
find_package(dearimgui CONFIG REQUIRED)
# the installed config has to find it too
list(APPEND PROJECT_DEPENDENCIES_FOR_PACKAGE "dearimgui CONFIG REQUIRED")
target_link_libraries(${PROJECT_NAME}
    PRIVATE
        dearimgui::dearimgui
)

target_compile_features(${PROJECT_NAME} PUBLIC "cxx_std_${REQUIRED_CPP_STANDARD}")

set_target_properties(${PROJECT_NAME} PROPERTIES PUBLIC_HEADER "${public_headers}")

set(PROJECT_NAMESPACE_FOR_PACKAGE "dearimgui")
include("Installing.cmake")
