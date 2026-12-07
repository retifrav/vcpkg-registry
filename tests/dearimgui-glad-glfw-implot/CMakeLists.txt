cmake_minimum_required(VERSION 3.22)

# graphics API to render with, OpenGL is the default, as it is the only one available on every desktop platform
set(RENDERER_OPTIONS
    "OpenGL"
    "Vulkan"
    "Metal"
)
set(RENDERER "OpenGL" CACHE STRING "Graphics API to render with: ${RENDERER_OPTIONS}")
set_property(CACHE RENDERER PROPERTY STRINGS ${RENDERER_OPTIONS})
if(NOT RENDERER IN_LIST RENDERER_OPTIONS)
    message(FATAL_ERROR "Unknown RENDERER value: ${RENDERER}, should be one of: ${RENDERER_OPTIONS}")
endif()
# the renderer also selects the `vcpkg.json` feature with its dependencies (`opengl`, `vulkan` or `metal`).
# This has to be done before `project()`, because vcpkg toolchain installs the manifest dependencies
# when the first `project()` call loads it
string(TOLOWER "${RENDERER}" RENDERER_FEATURE)
list(APPEND VCPKG_MANIFEST_FEATURES "${RENDERER_FEATURE}")

project("dearimgui-glad-glfw-implot"
    DESCRIPTION "Testing vcpkg ports for Dear ImGui, glad, GLFW and ImPlot"
    LANGUAGES CXX
)

# for builds without vcpkg, where the `metal` feature would not have stopped it already
if(RENDERER STREQUAL "Metal" AND NOT APPLE)
    message(FATAL_ERROR "Metal is available only on Apple platforms")
endif()

set(REQUIRED_CPP_STANDARD 17 CACHE STRING "Required C++ standard")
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

set(CMAKE_EXPORT_COMPILE_COMMANDS YES)

option(CRT_LINKAGE_STATIC "Link MSVC runtime statically" 0)
option(INSTALL_DEPENDENCIES_TOO "Installing vcpkg-resolved dependencies" 0)

set(CMAKE_DEBUG_POSTFIX "d" CACHE STRING "Filename postfix for libraries under DEBUG configuration")

add_executable(${CMAKE_PROJECT_NAME})

if(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND CRT_LINKAGE_STATIC)
    #add_compile_options("/MT")
    set_property(TARGET ${CMAKE_PROJECT_NAME}
        PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()

set(sources
    src/main.cpp
    src/functions.cpp
)
# one implementation of `src/renderer.h` for the selected graphics API
if(RENDERER STREQUAL "OpenGL")
    list(APPEND sources src/renderer-opengl.cpp)
elseif(RENDERER STREQUAL "Vulkan")
    list(APPEND sources src/renderer-vulkan.cpp)
elseif(RENDERER STREQUAL "Metal")
    enable_language(OBJCXX)
    list(APPEND sources src/renderer-metal.mm)
    # the Metal code relies on Automatic Reference Counting, like upstream's examples do
    set_source_files_properties(src/renderer-metal.mm
        PROPERTIES
            COMPILE_OPTIONS "-fobjc-arc"
    )
endif()

set(resource_files
    JetBrainsMono-ExtraLight.ttf
)

target_sources(${CMAKE_PROJECT_NAME}
    PRIVATE
        ${sources}
)

target_include_directories(${CMAKE_PROJECT_NAME}
    PRIVATE
        src
)

find_package(glfw3 CONFIG REQUIRED)
find_package(dearimgui CONFIG REQUIRED)
find_package(implot CONFIG REQUIRED)

target_link_libraries(${CMAKE_PROJECT_NAME}
    PRIVATE
        glfw
        dearimgui::dearimgui
        dearimgui::implot
)

if(RENDERER STREQUAL "OpenGL")
    find_package(OpenGL REQUIRED)
    find_package(glad CONFIG REQUIRED)

    target_link_libraries(${CMAKE_PROJECT_NAME}
        PRIVATE
            ${OPENGL_gl_LIBRARY}
            glad::glad
    )
elseif(RENDERER STREQUAL "Vulkan")
    # from system packages, as Dear ImGui's Vulkan backend itself (Vulkan SDK on Windows and Mac OS)
    find_package(Vulkan REQUIRED)

    target_link_libraries(${CMAKE_PROJECT_NAME}
        PRIVATE
            Vulkan::Vulkan
    )
elseif(RENDERER STREQUAL "Metal")
    target_link_libraries(${CMAKE_PROJECT_NAME}
        PRIVATE
            "-framework Metal"
            "-framework QuartzCore"
    )
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    target_link_libraries(${CMAKE_PROJECT_NAME}
        PRIVATE
            "-framework Cocoa"
            "-framework IOKit"
            "-framework CoreVideo"
    )
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    find_package(X11 REQUIRED)

    target_link_libraries(${CMAKE_PROJECT_NAME}
        PRIVATE
            ${CMAKE_DL_LIBS}
            ${CMAKE_THREAD_LIBS_INIT}
            ${X11_LIBRARIES}
    )
endif()

set_target_properties(${CMAKE_PROJECT_NAME}
    PROPERTIES
        DEBUG_POSTFIX "${CMAKE_DEBUG_POSTFIX}"
)

include(GNUInstallDirs)

install(TARGETS ${CMAKE_PROJECT_NAME}
    COMPONENT ${CMAKE_PROJECT_NAME}
)
install(FILES
    ${resource_files}
    DESTINATION ${CMAKE_INSTALL_BINDIR}
    COMPONENT ${CMAKE_PROJECT_NAME}
)
if(INSTALL_DEPENDENCIES_TOO)
    install(DIRECTORY "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/"
        DESTINATION ${CMAKE_INSTALL_PREFIX}
    )
endif()
