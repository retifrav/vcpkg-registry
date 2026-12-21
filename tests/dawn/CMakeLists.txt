cmake_minimum_required(VERSION 3.28)

project(
    "dawn-test"
    DESCRIPTION "Smoke test of the Dawn/tint package: SPIR-V to WGSL and the other writers with tint, shader modules and compute pipelines with Dawn"
    VERSION 1.0.0
    LANGUAGES CXX
)

set(REQUIRED_CPP_STANDARD 20 CACHE STRING "Required C++ standard")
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

set(CMAKE_EXPORT_COMPILE_COMMANDS 1)

option(CRT_LINKAGE_STATIC "Link MSVC runtime statically" 0)

# global debug postfix for libraries (executables still need to set it)
set(CMAKE_DEBUG_POSTFIX "d" CACHE STRING "Filename postfix for libraries under DEBUG configuration")

# here it's a top-level project for an executable, so CMAKE_PROJECT_NAME is fine
add_executable(${CMAKE_PROJECT_NAME})

if(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND CRT_LINKAGE_STATIC)
    if(POLICY CMP0091)
        cmake_policy(SET CMP0091 NEW)
    endif()
    set_property(TARGET ${CMAKE_PROJECT_NAME}
        PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()

set_target_properties(${CMAKE_PROJECT_NAME}
    PROPERTIES
        DEBUG_POSTFIX "${CMAKE_DEBUG_POSTFIX}"
)

target_sources(${CMAKE_PROJECT_NAME}
    PRIVATE
        src/main.cpp
)

find_package(Dawn CONFIG REQUIRED)
find_package(SPIRV-Tools CONFIG REQUIRED)

target_link_libraries(${CMAKE_PROJECT_NAME}
    PRIVATE
        dawn::tint_api
        dawn::tint_api_helpers
        SPIRV-Tools
)

# Dawn targets are not there with the `skip-building-dawn` feature and when building for WebAssembly
if(TARGET dawn::dawn_native)
    message(STATUS "Dawn targets are available, testing Dawn too")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE TEST_DAWN)
    target_link_libraries(${CMAKE_PROJECT_NAME}
        PRIVATE
            dawn::dawncpp_headers
            dawn::dawn_native
            dawn::dawn_proc
    )

    # the regression tests of Dawn's driver workarounds, run by run-workaround-tests.py (see README.md);
    # they need the Vulkan backend at runtime, without it the executable finds no Vulkan adapter
    set(WORKAROUND_TESTS "dawn-workaround-tests")
    add_executable(${WORKAROUND_TESTS})

    if(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND CRT_LINKAGE_STATIC)
        set_property(TARGET ${WORKAROUND_TESTS}
            PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
    endif()

    set_target_properties(${WORKAROUND_TESTS}
        PROPERTIES
            DEBUG_POSTFIX "${CMAKE_DEBUG_POSTFIX}"
    )

    target_sources(${WORKAROUND_TESTS}
        PRIVATE
            src/workarounds/cases.cpp
            src/workarounds/cases.h
            src/workarounds/main.cpp
    )

    target_link_libraries(${WORKAROUND_TESTS}
        PRIVATE
            dawn::dawncpp_headers
            dawn::dawn_native
            dawn::dawn_proc
    )

    # gives the frames of the executable, the statically linked Dawn included,
    # their names in the backtrace that the crash handler prints
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_options(${WORKAROUND_TESTS} PRIVATE -rdynamic)
    endif()
else()
    message(STATUS "Dawn targets are not available, testing only tint")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    # tint needs more than the default 64 KB of stack, see the port's usage
    target_link_options(${CMAKE_PROJECT_NAME} PRIVATE "-sSTACK_SIZE=1MB")
endif()

include(GNUInstallDirs)

install(TARGETS ${CMAKE_PROJECT_NAME})
if(TARGET dawn-workaround-tests)
    install(TARGETS ${WORKAROUND_TESTS})
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    # the target file is the JavaScript loader, which expects the module next to it
    install(FILES
        "$<TARGET_FILE_DIR:${CMAKE_PROJECT_NAME}>/$<TARGET_FILE_BASE_NAME:${CMAKE_PROJECT_NAME}>.wasm"
        DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()
