# Emscripten's ports mechanism does all the work, given the path of the port file. When compiling,
# emcc adds the include folders of the package; and when linking, it compiles `webgpu.cpp` (once,
# into its own cache) and adds the JavaScript libraries, so the same option is needed in both steps
if(NOT TARGET emdawnwebgpu::emdawnwebgpu)
    add_library(emdawnwebgpu::emdawnwebgpu INTERFACE IMPORTED)
    set_target_properties(emdawnwebgpu::emdawnwebgpu
        PROPERTIES
            INTERFACE_COMPILE_OPTIONS "--use-port=${CMAKE_CURRENT_LIST_DIR}/emdawnwebgpu.port.py"
            INTERFACE_LINK_OPTIONS "--use-port=${CMAKE_CURRENT_LIST_DIR}/emdawnwebgpu.port.py"
    )
endif()
