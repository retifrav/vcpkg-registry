cmake_minimum_required(VERSION 3.22)

set(DEARIMGUI_VERSION "0.0.0" CACHE STRING "Project version")

project("dearimgui"
    VERSION "${DEARIMGUI_VERSION}"
)

include(GNUInstallDirs)

# renderer backends
option(BACKEND_METAL   "Metal graphics backend"     0)
option(BACKEND_OPENGL2 "OpenGL 2 graphics backend"  0)
option(BACKEND_OPENGL3 "OpenGL 3 graphics backend"  1)
option(BACKEND_VULKAN  "Vulkan graphics backend"    0)
# ...and so on
# platform backends, independent of the renderer backends
option(PLATFORM_GLFW     "GLFW platform backend"    1)
#option(PLATFORM_SDL      "SDL platform backend"     0)
option(PLATFORM_WIN32    "Win32 platform backend"   0)
option(WITH_INTERNAL     "Using internal header(s)" 0)
option(WITH_STB_TEXTEDIT "Using STB textedit"       0)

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
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui_draw.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui_tables.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui_widgets.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui_demo.cpp
)
set(public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui.h
    ${CMAKE_CURRENT_SOURCE_DIR}/imconfig.h
    ${CMAKE_CURRENT_SOURCE_DIR}/misc/cpp/imgui_stdlib.h
)

# portfile deletes vendored `imstb_rectpack.h` and `imstb_truetype.h`, while `imgui_draw.cpp`
# (the only source that includes them) gets the `stb` port's headers instead (through the macros
# that upstream provides for that). Their implementations are compiled into the library as static
# functions (`STBRP_STATIC`, `STBTT_STATIC`), so no public header needs stb. Static library still
# exports it as `$<LINK_ONLY:stb::stb>`, so the installed config finds it too (as in `tinygltf` port)
find_package(stb CONFIG REQUIRED)
list(APPEND PROJECT_DEPENDENCIES_FOR_PACKAGE "stb CONFIG REQUIRED")
target_link_libraries(${PROJECT_NAME}
    PRIVATE
        stb::stb
)
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/imgui_draw.cpp
    PROPERTIES
        COMPILE_DEFINITIONS "IMGUI_STB_RECT_PACK_FILENAME=<stb/stb_rect_pack.h>;IMGUI_STB_TRUETYPE_FILENAME=<stb/stb_truetype.h>"
)

if(BACKEND_OPENGL2 OR BACKEND_OPENGL3)
    cmake_policy(PUSH)
    if(POLICY CMP0072)
        cmake_policy(SET CMP0072 NEW) # prefer GLVND
    endif()
    find_package(OpenGL REQUIRED)
    cmake_policy(POP)
    # the installed config has to find it too
    list(APPEND PROJECT_DEPENDENCIES_FOR_PACKAGE "OpenGL")

    #message(STATUS "OPENGL_FOUND: ${OPENGL_FOUND}")
    #message(STATUS "OPENGL_INCLUDE_DIR: ${OPENGL_INCLUDE_DIR}")

    # using imported target instead of library paths, because `${OPENGL_LIBRARIES}` expands
    # to local paths on the build host. Consumers resolve it themselves via `find_dependency()`
    # in the installed config. With GLVND it links both `OpenGL::OpenGL` and `OpenGL::GLX`,
    # and unlike `${OPENGL_LIBRARIES}` it does not bring GLU, which Dear ImGui does not need.
    # The target also carries `${OPENGL_INCLUDE_DIR}`, so that does not need to be added separately.
    # The linking scope is `PRIVATE`, because no public header includes GL headers and only
    # the backends sources call GL functions. Static library still exports it as `$<LINK_ONLY:OpenGL::GL>`
    target_link_libraries(${PROJECT_NAME}
        PRIVATE
            OpenGL::GL
    )
endif()

if(BACKEND_OPENGL2)
    list(APPEND sources
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_opengl2.cpp
    )
    list(APPEND public_headers
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_opengl2.h
    )
endif()

if(BACKEND_OPENGL3)
    list(APPEND sources
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    list(APPEND public_headers
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_opengl3.h
    )
endif()

if(BACKEND_VULKAN)
    # Vulkan headers and loader come from the system (Vulkan SDK on Windows and Mac OS,
    # distribution packages on Linux), as this registry has no port for the loader yet,
    # and besides that loader does not seem to be a trivial thing, so probably better
    # to rely on system packages
    find_package(Vulkan REQUIRED)
    # the installed config has to find it too
    list(APPEND PROJECT_DEPENDENCIES_FOR_PACKAGE "Vulkan")
    # using imported target instead of library paths, because `${Vulkan_LIBRARIES}` expands
    # to local paths on the build host. Consumers resolve it themselves via `find_dependency()`
    # in the installed config. It is `PUBLIC`, because the public `imgui_impl_vulkan.h` includes
    # `vulkan/vulkan.h` and uses Vulkan types in its API, so consumers need its include
    # directories too (which the target carries)
    target_link_libraries(${PROJECT_NAME}
        PUBLIC
            Vulkan::Vulkan
    )

    list(APPEND sources
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp
    )
    list(APPEND public_headers
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_vulkan.h
    )
endif()

if(BACKEND_METAL)
    enable_language(OBJCXX)

    list(APPEND sources
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_metal.mm
    )
    list(APPEND public_headers
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_metal.h
    )
    # the Objective-C variant of the backend is written for Automatic Reference Counting (ARC).
    # Without ARC it would leak, for instance, the framebuffer descriptor it allocates
    # on every frame (only its metal-cpp variant releases objects explicitly), and upstream's
    # own examples build it with `-fobjc-arc` too
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_metal.mm
        PROPERTIES
            COMPILE_OPTIONS "-fobjc-arc"
    )
    # `PRIVATE`, because the public header only forward-declares Metal types,
    # and static library exports them as `$<LINK_ONLY:...>` anyway
    target_link_libraries(${PROJECT_NAME}
        PRIVATE
            "-framework Metal"
            "-framework Foundation"
    )
endif()

if(PLATFORM_GLFW)
    list(APPEND sources
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    )
    # GLFW headers come from the `glfw3` package below. Upstream's `examples/libs/glfw/include`
    # has an old copy of them (GLFW 3.2.0) for its Windows examples, and as a non-system include
    # directory it would take precedence over the package's one, making `imgui_impl_glfw.cpp`
    # disable everything it does for GLFW 3.3 and newer (per-monitor DPI, gamepads, Wayland
    # detection, new cursors, etc)
    list(APPEND public_headers
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_glfw.h
    )

    find_package(glfw3 CONFIG REQUIRED)
    # the installed config has to find it too
    list(APPEND PROJECT_DEPENDENCIES_FOR_PACKAGE "glfw3 CONFIG REQUIRED")
    target_link_libraries(${PROJECT_NAME} PUBLIC glfw)
endif()

# if(PLATFORM_SDL)
#     list(APPEND sources
#         ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_sdl.cpp
#     )
#     list(APPEND public_headers
#         ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_sdl.h
#     )
# endif()

if(PLATFORM_WIN32)
    list(APPEND sources
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    )
    list(APPEND public_headers
        ${CMAKE_CURRENT_SOURCE_DIR}/backends/imgui_impl_win32.h
    )
endif()

if(WITH_INTERNAL)
    list(APPEND public_headers
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui_internal.h
    )
endif()

if(WITH_STB_TEXTEDIT)
    list(APPEND public_headers
        ${CMAKE_CURRENT_SOURCE_DIR}/imstb_textedit.h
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
        ${CMAKE_CURRENT_SOURCE_DIR}/misc/cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/backends
    PUBLIC
        # where top-level project will look for the library's public headers
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_compile_features(${PROJECT_NAME} PUBLIC "cxx_std_${REQUIRED_CPP_STANDARD}")

set_target_properties(${PROJECT_NAME} PROPERTIES PUBLIC_HEADER "${public_headers}")

#set(PROJECT_INCLUDES_NAME_FOR_PACKAGE "imgui")
set(PROJECT_NAMESPACE_FOR_PACKAGE "dearimgui")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")
