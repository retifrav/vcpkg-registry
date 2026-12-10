# Maintainer notes

<!-- MarkdownTOC -->

- [Which commit to use for a new version](#which-commit-to-use-for-a-new-version)
- [Dawn and tint relations](#dawn-and-tint-relations)
    - [Skipping the Dawn build](#skipping-the-dawn-build)
- [Feature requirements](#feature-requirements)
- [X11 and Wayland headers on Linux](#x11-and-wayland-headers-on-linux)
- [Figuring out features](#figuring-out-features)
- [Installed targets](#installed-targets)
    - [Headers from src/utils](#headers-from-srcutils)
    - [C++20 module interface](#c20-module-interface)
    - [C++20 in consuming projects](#c20-in-consuming-projects)
- [Dawn version hash](#dawn-version-hash)
- [Error injection](#error-injection)
- [GCC fixes](#gcc-fixes)

<!-- /MarkdownTOC -->

## Which commit to use for a new version

It would probably be okay to just take the latest to the date commit from `main` branch, but just in case it is better to pick the lastest from one of the recent `chromium` branches. For example, on 2026-04-20 the most fresh branch was `chromium/7802`, from which the commit hash was `afd3d886e5dca11c148021ea7ccf0f221c3abb2e`.

## Dawn and tint relations

It appears that on desktop one would like to build and link both Dawn and tint (*because debugging WebGPU in "native" environment is easier*). For web, however, one technically would only need the GLSL-to-WGSL transpiler (*which is tint*), because Dawn is already built into Chrome, and any WebGPU function called from Emscripten calls directly into Chrome and not Dawn.

Even better would be to just have Dawn/WGPU (*Chrome/Firefox*) transpile shaders, so one would not need to include a transpiler in one's build, but that wasn't possible before (*and probably still isn't now*).

### Skipping the Dawn build

One might want to skip building Dawn (*so only build tint*), which is controlled with the `skip-building-dawn` port feature. When targeting WebAssembly, the port always skips it, whether that feature is set or not: none of the Dawn libraries are built for Emscripten, and Dawn's WebGPU bindings for Emscripten come from the `emdawnwebgpu` port instead (*see `usage`*), which installs the package that Emscripten's own `--use-port=emdawnwebgpu` would download from GitHub in the middle of the build.

With Emscripten's default stack of 64 KB, tint overflows it in a Release build: on 2026-11-30 converting a 262-word SPIR-V compute shader to WGSL failed with `RuntimeError: table index is out of bounds` (*`-sSTACK_OVERFLOW_CHECK=2` reports it as a stack overflow*), and it worked with `-sSTACK_SIZE=1MB`. Debug builds did not show it. That is why `usage` suggests that linker option.

## Feature requirements

Upstream derives the tint readers/writers from the enabled backends (*`TINT_BUILD_SPV_WRITER` defaults to `DAWN_ENABLE_VULKAN` and so on*), but `vcpkg_check_features()` passes an explicit `OFF` for every feature that is not set, so those defaults never apply. When something Dawn needs is missing, Dawn still builds and installs, and only the consuming project fails, at link time (*because Dawn is a static library*) or at runtime. So unless Dawn is skipped, the portfile fails early when any of these is missing:

| Feature | Required when | Why (as of `chromium/8192`) |
|-|-|-|
| `wgsl-reader` | always | `src/dawn/native/ShaderModule.cpp` calls `tint::wgsl::reader::Parse()` unconditionally |
| `wgsl-writer` | with `spv-reader` | SPIR-V shader modules are converted to WGSL with `tint::wgsl::writer::ProgramFromIR()` |
| `spv-writer` | with `vulkan` | otherwise `src/dawn/native/vulkan/ShaderModuleVk.cpp` returns `TINT_BUILD_SPV_WRITER is not defined.` for every shader; the `vulkan` feature also depends on `dawn[spv-writer]` in `vcpkg.json` |
| `hlsl-writer` | Windows | D3D11 and D3D12 backends are always enabled on Windows and use the HLSL writer unconditionally |
| `msl-writer` | macOS, iOS | Metal backend is always enabled on Apple platforms |

The platform-specific ones are also default features for their platforms, as is `wgsl-reader` everywhere but Emscripten, so a plain `dawn` dependency builds. On a version update, check these again: grep `src/dawn/native` for `TINT_BUILD_` and for calls into `tint::<language>::reader`/`writer`. From `chromium/7977` to `chromium/8192` nothing changed there but names (*such as `ArrayLengthFromUniformOptions` becoming `ArrayLengthFromImmediateOptions` in the HLSL and GLSL writers*), and upstream added no reader or writer options.

On Linux the only GPU backends are Vulkan and OpenGL, and the port disables OpenGL (*`DAWN_ENABLE_DESKTOP_GL`/`DAWN_ENABLE_OPENGLES`*), so without the `vulkan` feature Dawn there has only the Null backend, which is fine for headless use but finds no real GPU adapter.

## X11 and Wayland headers on Linux

On Linux upstream enables `DAWN_USE_X11` by default, and the port does not change that, so building Dawn needs the X11 development headers from the system (*not from vcpkg*): `X11/Xlib.h`, `X11/Xlib-xcb.h` and `xcb/xcb.h`, all included by `src/dawn/common/xlib_with_undefs.h`. Dawn loads the libraries at runtime and does not link them. Upstream's `find_package(X11 REQUIRED)` only requires `Xlib.h`, so without `Xlib-xcb.h` (*Debian's `libx11-xcb-dev`, which the container image lacked on 2026-11-30*) the configuration succeeded and the build failed much later. The patch therefore checks the other two headers right after that `find_package()` in `src/dawn/native/CMakeLists.txt` and fails the configuration with the package names. Builds with `skip-building-dawn` and for Emscripten do not need any of it.

Since `chromium/7977` upstream enables `DAWN_USE_WAYLAND` on Linux by default as well, and that needs no system headers: it only defines `VK_USE_PLATFORM_WAYLAND_KHR`, and `vulkan/vulkan_wayland.h` from `vulkan-headers` uses the Wayland types as incomplete `struct wl_display*`/`struct wl_surface*` without including `wayland-client.h` (*the container image had no Wayland headers on 2026-11-30, and the `vulkan` build succeeded*).

## Figuring out features

It isn't(?) trivial to determine the right set of default features, as they differ per platform. I would probably suggest doing so via `features`/`default-features` in the project's `vcpkg.json`:

``` json
{
    "dependencies": [],
    "default-features":
    [
        "webgpu"
    ],
    "features":
    {
        "webgpu-with-vulkan":
        {
            "description": "WebGPU capabilities with Vulkan",
            "dependencies":
            [
                {
                    "name": "dawn",
                    "features":
                    [
                        "glsl-writer",
                        "spv-reader",
                        "spv-writer",
                        "vulkan",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "linux"
                },
                {
                    "name": "dawn",
                    "features":
                    [
                        "glsl-writer",
                        "hlsl-writer",
                        "spv-reader",
                        "spv-writer",
                        "vulkan",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "windows & !uwp"
                }
            ]
        },
        "webgpu":
        {
            "description": "WebGPU capabilities",
            "dependencies":
            [
                {
                    "name": "dawn",
                    "features":
                    [
                        "glsl-writer",
                        "spv-reader",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "linux"
                },
                {
                    "name": "dawn",
                    "features":
                    [
                        "glsl-writer",
                        "hlsl-writer",
                        "spv-reader",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "windows & !uwp"
                },
                {
                    "name": "dawn",
                    "features":
                    [
                        "msl-writer",
                        "spv-reader",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "osx"
                },
                {
                    "name": "dawn",
                    "features":
                    [
                        "spv-reader",
                        "wgsl-writer"
                    ],
                    "platform": "emscripten"
                }
            ]
        }
    }
}
```

## Installed targets

Upstream only installs the monolithic `webgpu_dawn` library, and the `TINT_ENABLE_INSTALL` option installs tint libraries without exporting them, so `001-dependencies-discovery-and-installation.patch` replaces both with its own installation at the end of the top-level `CMakeLists.txt`. That exports a few root targets meant for consuming projects (*`tint_api` and `tint_api_helpers`, plus `dawn_native`, `dawn_proc`, `dawncpp_headers` and the like when Dawn is built*), together with every target that they link to, which a function there collects by walking `LINK_LIBRARIES`/`INTERFACE_LINK_LIBRARIES`. Listing the targets by hand does not work, because which tint targets exist and which of them `tint_api` links depends on the combination of features: on 2026-11-30 a hand-maintained list worked only when both `spv-reader` and `wgsl-writer` were enabled.

All the other libraries are excluded from `all`, so they are not built at all: tint's `tint_add_target()` already creates its libraries with `EXCLUDE_FROM_ALL`, and the installation excludes every other library of the project too (*such as Dawn's test and sample utilities*). That is what makes `hlsl-writer` buildable outside of Windows: `tint_lang_hlsl_validate` needs `dxcapi.h` from the Windows SDK, but it is not linked by `tint_api`, so it is never built. When adding a new root target, check the `Dawn: exporting targets` line in the configure log. `tint_api_helpers` became one in 2026.8.26: it has `tint::GenerateBindings()` (*`tint/api/helpers/generate_bindings.h`*), which makes the `bindings` for the options of the SPIR-V, HLSL and MSL writers, the way tint's own command-line tool does, and `tint_api` does not link it, so until then its header was installed, but its library was not. The GLSL writer has its own `tint::glsl::writer::GenerateBindings()` in `tint_lang_glsl_writer_helpers`, which is not a root, so it is still not installed.

Dawn and tint add some compile options as `PUBLIC` for their own targets (*`/utf-8` and `/Zc:preprocessor` with MSVC, and `-Wno-shadow` and other warnings that Abseil headers cause, in `src/cmake/DawnCompilerExtraFlags.cmake` and in the `abseil` dependency handling of `src/tint/CMakeLists.txt`*). The patch wraps them in `$<BUILD_INTERFACE:…>`, so that they don't reach consuming projects. Since `chromium/8192` that includes the Clang-only Abseil warnings in `DawnCompilerExtraFlags.cmake` (*`-Wno-gcc-compat`, `-Wno-unreachable-code-break` and `-Wno-nullability-extension`, `PRIVATE` until then*), which a GCC build does not show. The same three in `src/tint/CMakeLists.txt` do show up in an Emscripten build (*on 2026-11-30 they reached exported tint targets such as `tint_lang_wgsl_writer_ast_printer`, and `DawnTargets.cmake` had no `INTERFACE_COMPILE_OPTIONS`*), but the ones in `DawnCompilerExtraFlags.cmake` reached only `dawn_crash_handler` there, which is not exported, so for the exported Dawn targets they can only be checked with a desktop Clang build (*macOS*). On a version update, check that `share/Dawn/DawnTargets.cmake` in the installed package has no `INTERFACE_COMPILE_OPTIONS`.

Since `chromium/8192` `src/utils/CMakeLists.txt` has `dawn_utils_config`, an `INTERFACE` library with the source root as include directory and the definitions that used to be in `dawn_internal_config` (*`DAWN_HAVE_UTILS_BUILD_CONFIG`, `DAWN_ENABLE_ASSERTS` in Debug, and `NOMINMAX` and `WIN32_LEAN_AND_MEAN` on Windows*). `dawn_shared_utils` links it as `PUBLIC`, so it is exported, and the patch wraps both the include directory (*an exported target cannot have a source path there*) and the definitions in `$<BUILD_INTERFACE:…>`. Consuming projects never got those definitions before either, because `dawn_internal_config` is linked as `PRIVATE`, which for static libraries exports only as `$<LINK_ONLY:…>`.

Upstream added `webgpu_upstream_cpp_headers` in `chromium/8192`, an `INTERFACE` library with WebGPU C++ headers generated for the upstream `webgpu.h` of whichever implementation is targeted (*not Dawn's own `webgpu.h`*), which upstream installs only with `DAWN_ENABLE_INSTALL`. It is not a root here, so the port does not export it: a project using Dawn has `dawncpp_headers`, and for WebAssembly the C++ headers come from the `emdawnwebgpu` port.

The `monolithic` feature was removed in port version 2, because the two installations would export into the same `DawnTargets` set; the patched project fails when `DAWN_BUILD_MONOLITHIC_LIBRARY` is anything but `OFF`.

### Headers from src/utils

Since `chromium/7977` `src/utils/` is a static library (*`dawn_shared_utils`*) instead of a header-only one, with 13 headers (*14 on Windows*). `dawn_add_library()` adds `HEADERS` as `PUBLIC` sources, and an exported target cannot have source-tree paths there, so the patch turns the whole list into `$<BUILD_INTERFACE:…>` paths with one `list(TRANSFORM)`, which also covers headers that a later version adds.

Of those headers only `compiler.h` is installed (*into `include/dawn/utils/`*), as no other is included by an installed header. Until 2026.8.26 `numeric.h` was installed too, although nothing included it, and at `chromium/7977` it includes `src/utils/assert.h` and `src/utils/underlying_type.h`, which are not installed. The portfile rewrites the `src/tint/` and `src/utils/` includes in all the installed tint headers (*at `chromium/7977` five of them include `src/utils/compiler.h`, up from two, and at `chromium/8192` thirteen, among them `tint/utils/containers/vector.h`, so practically every translation unit that includes `<tint/tint.h>` gets it*), and then fails if any installed header still includes something from `src/` or a `dawn/utils/` header that is not installed.

Since `chromium/8192` `compiler.h` begins with two `#error` checks of Dawn's own build configuration: one that `DAWN_HAVE_UTILS_BUILD_CONFIG` is defined, and one that either `NDEBUG` or `DAWN_ENABLE_ASSERTS` is. Both definitions come from `dawn_utils_config`, which the patch keeps inside the build (*see above*), and exporting them would not help, because the exported targets come from the Release configuration, so a consuming project's Debug build would still have neither `NDEBUG` nor `DAWN_ENABLE_ASSERTS`. The portfile therefore removes that block from the installed copy only, so Dawn's own build still checks itself, and it does so without `IGNORE_UNCHANGED`, so an upstream change to that block fails the port.

### C++20 module interface

Since `chromium/7977` `src/dawn/CMakeLists.txt` also builds a C++20 module interface for `webgpu_cpp` (*`dawncpp_module`, an `OBJECT` library with a `CXX_MODULES` file set that `dawncpp_headers` links*), whenever `src/cmake/DawnCompilerChecks.cmake` detects module support, which it does with CMake 3.28 or newer, Ninja and GCC or MSVC (*or Clang with `clang-scan-deps`*), so in practically every vcpkg build. It would then be exported through `dawncpp_headers` without its file set being installed, and a module interface is tied to the compiler and flags it was built with anyway, so the portfile passes `DAWN_SUPPORTS_CXX_MODULES=OFF`: with the result variable already defined, `check_cxx_source_compiles()` skips the check.

Since `chromium/8192` upstream installs `dawncpp_module` itself, inside the same `if(DAWN_SUPPORTS_CXX_MODULES)` block: into the `DawnTargets` export set as `cpp_module`, with its `CXX_MODULES` file set at `DESTINATION "."` (*the package root, which a vcpkg package must not have files in*). So the missing file set is no longer a reason for the `OFF`, but the destination and the requirements on consuming projects (*CMake 3.28, Ninja and a compiler with module support*) still are; enabling it would be a feature of its own.

### C++20 in consuming projects

The installed C++ headers need C++20. The generated `webgpu/webgpu_cpp.h` (*which `dawn/native/DawnNative.h`, `webgpu/webgpu_glfw.h` and the rest of the C++ API include*) includes `<span>` and uses `explicit(false)` and dependent names without `typename` (*`using BufferMapCallback = detail::CallbackTypeBase<…>::Callback;`*), and `dawn/platform/DawnPlatform.h`, `dawn/wire/*.h` and the tint headers fail as C++17 too.

Upstream passes the requirement on to consuming projects only through `dawncpp_module` (*`target_compile_features(dawncpp_module PUBLIC cxx_std_20)`, and `dawncpp_headers` links it as `INTERFACE`*), which the port disables (*see above*), so the exported targets had no compile features at all, and a C++17 project failed in Dawn's headers. Since 2026.11.29 the patch adds `cxx_std_20` as an `INTERFACE` compile feature to every root target except `dawn_headers` and `dawn_proc`, which are the C API. A consuming target with `CMAKE_CXX_STANDARD 17` then gets `-std=c++20`, because CMake uses the highest standard that is required.

On a version update, check that the C++ roots in `share/Dawn/DawnTargets.cmake` have `INTERFACE_COMPILE_FEATURES "cxx_std_20"`, and that `dawn_headers` and `dawn_proc` still have no C++ in their headers. If upstream starts declaring the requirement on `dawncpp_headers` or on the tint targets itself, the patch can drop its part.

## Dawn version hash

Since `chromium/7977` the `dawn_version` target (*linked by `dawn_common`, and since `chromium/8192` by `dawn_headers` as well*) generates the Dawn version, which Dawn uses in its cache keys, from `generator/dawn_version_generator.py`, and that one runs `git rev-parse HEAD` in the source directory. vcpkg's source tree is not a Git checkout, so that gives either nothing (*and then Dawn disables what depends on the hash*) or, when the buildtrees are inside some other repository (*such as a cloned vcpkg*), the commit hash of that repository. The patch therefore adds a `DAWN_VERSION_FILE` cache variable to `src/dawn/CMakeLists.txt`, which is passed to the generator as `--version-file`, and the portfile writes `COMMIT_HASH` into such a file. At `chromium/7977` the generator read the file as it was, without stripping it, and required exactly 40 characters, so the file must not end with a newline; at `chromium/8192` it strips the string first, and the portfile still writes it without one.

Since `chromium/8192` the generator takes a `gen` subcommand first and a required `--version-json` (*`src/dawn/dawn_version.json`, the stable API versions*), and it writes a public header, `dawn/dawn_version.h` in `gen/include/` (*with the hash as bytes and a major and minor version*), which `dawn_headers` lists and which the patch installs with the rest of `gen/include/`. The patch builds the whole parameter list, and appends `--version-file` only when `DAWN_VERSION_FILE` is set.

## Error injection

`chromium/8192` added the `DAWN_ENABLE_ERROR_INJECTION` option, which defaults to `ON` in Debug builds and defines `DAWN_ENABLE_ERROR_INJECTION` for `dawn_internal_config`, enabling fake failures of native API calls for Dawn's tests. Before that, the CMake build never defined it. The portfile passes `OFF`: otherwise the Debug and Release libraries would differ, and the functions that `dawn/native/DawnNative.h` declares under that definition are not available to consuming projects anyway, because they never get the definition (*`dawn_internal_config` is linked as `PRIVATE`*).

## GCC fixes

Port versions 1 and 2 of 2026.4.19 carried `004-gcc-build-fixes.patch` with two upstream fixes for GCC versions newer than 14, which `chromium/7802` predates. `chromium/7977` contains both, so the patch was dropped in 2026.8.26, and `chromium/8192` contains all four commits named below. If a version is ever based on an older commit, these are what it needs:

- `97fb4fc18c5c0ad61335f9c782460820389b2e5f` (2026-06-02), `type_matchers.h`: `MatchVec<N>` and `MatchMat<C, R>` become `constexpr`. Without it the generated `src/tint/lang/core/intrinsic/data.cc` fails with `call to non-'constexpr' function 'bool tint::core::intrinsic::MatchVec(...) [with unsigned int N = 2]' [-Winvalid-constexpr]`, an error because the project compiles with `-pedantic-errors`. It was reported on Arch Linux on 2026-11-30, and GCC 14.2 compiles the same file without the fix.
- `ityp_array.h`: `operator==` is written out instead of `= default`, because GCC fails on it when `ityp::array` is instantiated with `ObjectStore` (*Dawn Wire's `PerObjectType<ObjectStore>`, which is built regardless of features*). Upstream added this in `c6796264c02a635939615fe520e4dcf9fe68525d` (2026-06-02), lost it again in `88648fc0694cfe66e74cc576f1f2f60d4eb2072a` (2026-09-01) and restored it in `a37014407e3f71b82301abaaa389eaa353fed30d` (2026-09-04). `chromium/7977` branched off in between the first two, so it has the fix; a base commit that contains `88648fc0694cfe66e74cc576f1f2f60d4eb2072a` but not `a37014407e3f71b82301abaaa389eaa353fed30d` would need it again (*check with `git merge-base --is-ancestor`*).
