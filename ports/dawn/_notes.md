# Maintainer notes

<!-- MarkdownTOC -->

- [Which commit to use for a new version](#which-commit-to-use-for-a-new-version)
- [Dawn and tint relations](#dawn-and-tint-relations)
    - [Skipping the Dawn build](#skipping-the-dawn-build)
- [Feature requirements](#feature-requirements)
- [X11 headers on Linux](#x11-headers-on-linux)
- [Figuring out features](#figuring-out-features)
- [Installed targets](#installed-targets)
- [Backported GCC fixes](#backported-gcc-fixes)

<!-- /MarkdownTOC -->

## Which commit to use for a new version

It would probably be okay to just take the latest to the date commit from `main` branch, but just in case it is better to pick the lastest from one of the recent `chromium` branches. For example, on 2026-04-20 the most fresh branch was `chromium/7802`, from which the commit hash was `afd3d886e5dca11c148021ea7ccf0f221c3abb2e`.

## Dawn and tint relations

It appears that on desktop one would like to build and link both Dawn and tint (*because debugging WebGPU in "native" environment is easier*). For web, however, one technically would only need the GLSL-to-WGSL transpiler (*which is tint*), because Dawn is already built into Chrome, and any WebGPU function called from Emscripten calls directly into Chrome and not Dawn.

Even better would be to just have Dawn/WGPU (*Chrome/Firefox*) transpile shaders, so one would not need to include a transpiler in one's build, but that wasn't possible before (*and probably still isn't now*).

### Skipping the Dawn build

One might want to skip building Dawn (*so only build tint*), which is controlled with the `skip-building-dawn` port feature. When targeting WebAssembly, the port always skips it, whether that feature is set or not: none of the Dawn libraries are built for Emscripten, and Dawn's WebGPU bindings for Emscripten come from Emscripten's own `--use-port=emdawnwebgpu` instead (*see `usage`*).

With Emscripten's default stack of 64 KB, tint overflows it in a Release build: on 2026-11-30 converting a 262-word SPIR-V compute shader to WGSL failed with `RuntimeError: table index is out of bounds` (*`-sSTACK_OVERFLOW_CHECK=2` reports it as a stack overflow*), and it worked with `-sSTACK_SIZE=1MB`. Debug builds did not show it. That is why `usage` suggests that linker option.

## Feature requirements

Upstream derives the tint readers/writers from the enabled backends (*`TINT_BUILD_SPV_WRITER` defaults to `DAWN_ENABLE_VULKAN` and so on*), but `vcpkg_check_features()` passes an explicit `OFF` for every feature that is not set, so those defaults never apply. When something Dawn needs is missing, Dawn still builds and installs, and only the consuming project fails, at link time (*because Dawn is a static library*) or at runtime. So unless Dawn is skipped, the portfile fails early when any of these is missing:

| Feature | Required when | Why (as of `chromium/7802`) |
|-|-|-|
| `wgsl-reader` | always | `src/dawn/native/ShaderModule.cpp` calls `tint::wgsl::reader::Parse()` unconditionally |
| `wgsl-writer` | with `spv-reader` | SPIR-V shader modules are converted to WGSL with `tint::wgsl::writer::ProgramFromIR()` |
| `spv-writer` | with `vulkan` | otherwise `src/dawn/native/vulkan/ShaderModuleVk.cpp` returns `TINT_BUILD_SPV_WRITER is not defined.` for every shader; the `vulkan` feature also depends on `dawn[spv-writer]` in `vcpkg.json` |
| `hlsl-writer` | Windows | D3D11 and D3D12 backends are always enabled on Windows and use the HLSL writer unconditionally |
| `msl-writer` | macOS, iOS | Metal backend is always enabled on Apple platforms |

The platform-specific ones are also default features for their platforms, as is `wgsl-reader` everywhere but Emscripten, so a plain `dawn` dependency builds. On a version update, check these again: grep `src/dawn/native` for `TINT_BUILD_` and for calls into `tint::<language>::reader`/`writer`.

On Linux the only GPU backends are Vulkan and OpenGL, and the port disables OpenGL (*`DAWN_ENABLE_DESKTOP_GL`/`DAWN_ENABLE_OPENGLES`*), so without the `vulkan` feature Dawn there has only the Null backend, which is fine for headless use but finds no real GPU adapter.

## X11 headers on Linux

On Linux upstream enables `DAWN_USE_X11` by default, and the port does not change that, so building Dawn needs the X11 development headers from the system (*not from vcpkg*): `X11/Xlib.h`, `X11/Xlib-xcb.h` and `xcb/xcb.h`, all included by `src/dawn/common/xlib_with_undefs.h`. Dawn loads the libraries at runtime and does not link them. Upstream's `find_package(X11 REQUIRED)` only requires `Xlib.h`, so without `Xlib-xcb.h` (*Debian's `libx11-xcb-dev`, which the container image lacked on 2026-11-30*) the configuration succeeded and the build failed much later. The patch therefore checks the other two headers right after that `find_package()` in `src/dawn/native/CMakeLists.txt` and fails the configuration with the package names. Builds with `skip-building-dawn` and for Emscripten do not need any of it.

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

Upstream only installs the monolithic `webgpu_dawn` library, and the `TINT_ENABLE_INSTALL` option installs tint libraries without exporting them, so `001-dependencies-discovery-and-installation.patch` replaces both with its own installation at the end of the top-level `CMakeLists.txt`. That exports a few root targets meant for consuming projects (*`tint_api`, plus `dawn_native`, `dawn_proc`, `dawncpp_headers` and the like when Dawn is built*), together with every target that they link to, which a function there collects by walking `LINK_LIBRARIES`/`INTERFACE_LINK_LIBRARIES`. Listing the targets by hand does not work, because which tint targets exist and which of them `tint_api` links depends on the combination of features: on 2026-11-30 a hand-maintained list worked only when both `spv-reader` and `wgsl-writer` were enabled.

All the other libraries are excluded from `all`, so they are not built at all: tint's `tint_add_target()` already creates its libraries with `EXCLUDE_FROM_ALL`, and the installation excludes every other library of the project too (*such as Dawn's test and sample utilities*). That is what makes `hlsl-writer` buildable outside of Windows: `tint_lang_hlsl_validate` needs `dxcapi.h` from the Windows SDK, but it is not linked by `tint_api`, so it is never built. When adding a new root target, check the `Dawn: exporting targets` line in the configure log.

Dawn and tint add some compile options as `PUBLIC` for their own targets (*`/utf-8` and `/Zc:preprocessor` with MSVC, and `-Wno-shadow` and other warnings that Abseil headers cause, in `src/cmake/DawnCompilerExtraFlags.cmake` and in the `abseil` dependency handling of `src/tint/CMakeLists.txt`*). The patch wraps them in `$<BUILD_INTERFACE:…>`, so that they don't reach consuming projects. On a version update, check that `share/Dawn/DawnTargets.cmake` in the installed package has no `INTERFACE_COMPILE_OPTIONS`.

The `monolithic` feature was removed in port version 2, because the two installations would export into the same `DawnTargets` set; the patched project fails when `DAWN_BUILD_MONOLITHIC_LIBRARY` is anything but `OFF`.

## Backported GCC fixes

`004-gcc-build-fixes.patch` backports two upstream fixes for GCC versions newer than 14, which `chromium/7802` predates. Before updating, check whether the new commit already contains them (`git merge-base --is-ancestor <fix> <new-commit>`), and drop the corresponding hunk if it does:

- `97fb4fc18c5c0ad61335f9c782460820389b2e5f` (2026-06-02), `type_matchers.h`: `MatchVec<N>` and `MatchMat<C, R>` become `constexpr`. Without it the generated `src/tint/lang/core/intrinsic/data.cc` fails with `call to non-'constexpr' function 'bool tint::core::intrinsic::MatchVec(...) [with unsigned int N = 2]' [-Winvalid-constexpr]`, an error because the project compiles with `-pedantic-errors`. It was reported on Arch Linux on 2026-11-30, and GCC 14.2 compiles the same file without the fix.
- `ityp_array.h`: `operator==` is written out instead of `= default`, because GCC fails on it when `ityp::array` is instantiated with `ObjectStore` (Dawn Wire's `PerObjectType<ObjectStore>`, which is built regardless of features). Upstream added this in `c6796264c02a635939615fe520e4dcf9fe68525d` (2026-06-02), lost it again in `88648fc0694cfe66e74cc576f1f2f60d4eb2072a` (2026-09-01) and restored it in `a37014407e3f71b82301abaaa389eaa353fed30d` (2026-09-04), so the one to check for is `a37014407e3f71b82301abaaa389eaa353fed30d`. Upstream's version is `constexpr`, which the pinned code isn't, so the backport isn't either. It was included pre-emptively: the Arch build stopped at the tint error above, so it isn't known whether that GCC actually hits this one.
