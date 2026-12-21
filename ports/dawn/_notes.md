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
- [Vulkan driver IDs](#vulkan-driver-ids)
- [Testing the installed port](#testing-the-installed-port)
    - [Feature sets](#feature-sets)
    - [The consumer](#the-consumer)
    - [Driver workaround tests](#driver-workaround-tests)

<!-- /MarkdownTOC -->

## Which commit to use for a new version

Take the Dawn commit that the newest Chrome Stable release was built from, or the head of that release's branch, when the branch has cherry-picks after that commit that change code the port builds. Dawn has no releases and no release tags: dawn.googlesource.com has no tags at all, and the `vYYYYMMDD.HHMMSS` tags of the GitHub mirror are nightly builds of `main` (*"provided as a best-effort service", made by `.github/workflows/release.yml`*), none of them on a release branch (*the `emdawnwebgpu` port takes its package from those, see its `_notes.md`*). A Chrome release is what gets tested and gets the security cherry-picks, so its Dawn commit is the closest thing to a released version. A `chromium/<number>` branch that no milestone uses is only a snapshot of `main` and no better than `main` itself (*`chromium/8192` and `chromium/8223`, and `chromium/7802`, from which version `2026.4.19` was taken on 2026-04-20, as `afd3d886e5dca11c148021ea7ccf0f221c3abb2e`*). Chromium's dashboard tells which branch is a milestone's, and which Dawn commit each Chrome version was built from (*`hashes.dawn`*). The `git log` needs a commit-only clone of upstream (*`git clone --bare --filter=tree:0 https://dawn.googlesource.com/dawn dawn.git`, 18 MB, under a minute*):

``` sh
$ curl -s 'https://chromiumdash.appspot.com/fetch_milestones?only_branched=true' | jq -c '.[] | select(.schedule_active) | {milestone, chromium_branch, schedule_phase}'
$ curl -s 'https://chromiumdash.appspot.com/fetch_releases?channel=Stable&platform=Windows&num=6' | jq -r '.[] | "\(.version) \(.hashes.dawn)"'
$ git -C dawn.git log --format='%h %cs %s' <Dawn commit of the newest Stable>..chromium/<its branch>
```

Whether a cherry-pick matters is mostly a judgement, as the crbugs of security fixes stay restricted for months: take the head when a cherry-pick after the Stable commit fixes code that the port builds (*`5814f491` in tint's GLSL writer*), and stay on the Stable commit when they change only what the port does not use (*`DEPS`, tests, CTS expectations, the OpenGL backend*). A milestone that is still in Beta (*M161, `chromium/8219`, on 2026-12-21*) is not taken. The fetch with `platform=Linux` can lag behind: on 2026-12-21 it had nothing newer than Chrome 159, while Windows, Mac and Android had 160.

Version `2026.12.17` is `90645887` (*`906458871d19b28c4a6f518dfd441be46c32f1ba`*) on `chromium/8195`, the release branch of Chrome 160. That branch is `chromium/8192` plus 4 commits of `main` up to where it was made (*a V8 and an ANGLE roll, a Kotlin test fix and `edffdfe2` "D3D11: Cap maxStorageBufferBindingSize to 2 GiB - 4"*), followed by the cherry-picks of fixes from `main` (*`[M160]` in their subjects*), 21 of them up to `90645887`. On 2026-12-21 Chrome Stable was 160.0.8195.45 for Windows and Mac and 160.0.8195.60 for Android, all three built from `483bcc46`. The two commits after it are `5814f491`, which extends a member key length check of tint's GLSL writer to workgroup variables, and `90645887`, which only moves the DXC pin in `DEPS` that the port does not use, so by the rule above the `REF` is `90645887`. The branch got one more cherry-pick after that, `cd843746` (*2026-12-18*), which changes nothing but `webgpu-cts/expectations.txt`, so the `REF` stays.

A `chromium/<number>` branch starts as a snapshot of `main`, and the one that becomes the release branch of a Chrome milestone then gets the cherry-picks for that milestone, so its head can have fixes that a newer snapshot of `main` has as well, but an older one does not. `git branch --contains <commit>` in the clone tells which branch has a cherry-pick, and Chromium's dashboard which milestone a branch is (*on 2026-12-21: `chromium/8219` is M161, `chromium/8195` M160, `chromium/8154` M159, `chromium/8078` M156, `chromium/7871` M150*). A branch with a suffix (*`chromium/8195_48`*) is an earlier point of such a release branch, frozen when a Chrome build was made from it (*`chromium/8195_48` and `_64` both point at `483bcc46`*). The version is the date of the commit in UTC (*`afdeef94` of 2026-11-28 16:57 −0800 is `2026.11.29`, and `90645887` of 2026-12-16 18:26 −0800 is `2026.12.17`*).

`main` removes the polyfills of the AMD Mesa < 25.3 workaround (*`f3b09eff` "[tint] Remove AMD Mesa < 25.3 float unary polyfills", 2026-12-07*), which `chromium/8195` does not have, but `chromium/8223` and later snapshots of `main` do. This registry assumes a current Mesa, so a `REF` with that commit needs no patch to keep them, only the `amd-float-unary` case of `tests/dawn/` goes (*see [testing the installed port](#testing-the-installed-port)*).

After picking the commit, check whether `003-vulkan-headers-older-driver-ids.patch` is still needed (*see [Vulkan driver IDs](#vulkan-driver-ids)*), and test the installs of the new version (*see [testing the installed port](#testing-the-installed-port)*).

## Dawn and tint relations

It appears that on desktop one would like to build and link both Dawn and tint (*because debugging WebGPU in "native" environment is easier*). For web, however, one technically would only need the GLSL-to-WGSL transpiler (*which is tint*), because Dawn is already built into Chrome, and any WebGPU function called from Emscripten calls directly into Chrome and not Dawn.

Even better would be to just have Dawn/WGPU (*Chrome/Firefox*) transpile shaders, so one would not need to include a transpiler in one's build, but that wasn't possible before (*and probably still isn't now*).

### Skipping the Dawn build

One might want to skip building Dawn (*so only build tint*), which is controlled with the `skip-building-dawn` port feature. When targeting WebAssembly, the port always skips it, whether that feature is set or not: none of the Dawn libraries are built for Emscripten, and Dawn's WebGPU bindings for Emscripten come from the `emdawnwebgpu` port instead (*see `usage`*), which installs the package that Emscripten's own `--use-port=emdawnwebgpu` would download from GitHub in the middle of the build.

With Emscripten's default stack of 64 KB, tint overflows it in a Release build: on 2026-11-30 converting a 262-word SPIR-V compute shader to WGSL failed with `RuntimeError: table index is out of bounds` (*`-sSTACK_OVERFLOW_CHECK=2` reports it as a stack overflow*), and it worked with `-sSTACK_SIZE=1MB`. Debug builds did not show it. That is why `usage` suggests that linker option.

## Feature requirements

Upstream derives the tint readers/writers from the enabled backends (*`TINT_BUILD_SPV_WRITER` defaults to `DAWN_ENABLE_VULKAN` and so on*), but `vcpkg_check_features()` passes an explicit `OFF` for every feature that is not set, so those defaults never apply. When something Dawn needs is missing, Dawn still builds and installs, and only the consuming project fails, at link time (*because Dawn is a static library*) or at runtime. So unless Dawn is skipped, the portfile fails early when any of these is missing:

| Feature | Required when | Why (as of `chromium/8195`) |
|-|-|-|
| `wgsl-reader` | always | `src/dawn/native/ShaderModule.cpp` calls `tint::wgsl::reader::Parse()` unconditionally |
| `wgsl-writer` | with `spv-reader` | SPIR-V shader modules are converted to WGSL with `tint::wgsl::writer::ProgramFromIR()` |
| `spv-writer` | with `vulkan` | otherwise `src/dawn/native/vulkan/ShaderModuleVk.cpp` returns `TINT_BUILD_SPV_WRITER is not defined.` for every shader; the `vulkan` feature also depends on `dawn[spv-writer]` in `vcpkg.json` |
| `hlsl-writer` | Windows | D3D11 and D3D12 backends are always enabled on Windows and use the HLSL writer unconditionally |
| `msl-writer` | macOS, iOS | Metal backend is always enabled on Apple platforms |

The platform-specific ones are also default features for their platforms, as is `wgsl-reader` everywhere but Emscripten, so a plain `dawn` dependency builds. On a version update, check these again: grep `src/dawn/native` for `TINT_BUILD_` and for calls into `tint::<language>::reader`/`writer`. From `chromium/7977` to `chromium/8192` nothing changed there but names (*such as `ArrayLengthFromUniformOptions` becoming `ArrayLengthFromImmediateOptions` in the HLSL and GLSL writers*), and upstream added no reader or writer options. From `chromium/8192` to `chromium/8195` nothing changed there at all (*the `TINT_BUILD_` names and the reader and writer calls in `src/dawn/native`, and the `TINT_BUILD_` options of the CMake files, compared on 2026-12-21*).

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

## Vulkan driver IDs

`VulkanDeviceInfo::IsMesaDriver()` in `src/dawn/native/vulkan/VulkanInfo.cpp` came with the fix of CVE-2026-153232 (*`572233b5` on `main`, and its cherry-pick `81d24661` in `chromium/8195`*). It lists every `VkDriverId` in a `switch` without a `default`, so that the compiler warns about a new one, and that includes `VK_DRIVER_ID_APEX`, `VK_DRIVER_ID_NIKKI` and `VK_DRIVER_ID_MOMOTEN`, which Vulkan-Headers 1.4.366 added, and `VK_DRIVER_ID_AURORA_BOREALIS` of 1.4.367. Upstream builds against the Vulkan-Headers of its `DEPS` (*`d277a0a3` at `chromium/8195`*), while the `vulkan-headers` port is `vulkan-sdk-1.4.363.0`, as are the other Vulkan SDK ports of this registry (*`vulkan-utility-libraries`, `spirv-headers`, `spirv-tools`, `glslang`, `spirv-cross`*), and its `vulkan_core.h` ends the list at `VK_DRIVER_ID_RESERVED_31`. Without a patch the `vulkan` feature fails with `'VK_DRIVER_ID_APEX' was not declared in this scope`, and the same with the three others.

`003-vulkan-headers-older-driver-ids.patch` wraps those case labels in `#if VK_HEADER_VERSION >= 366` and `>= 367`, the way later snapshots of `main` (*`chromium/8223`*) guard the newer `VK_DRIVER_ID_MESA_DORAJI` (*`>= 371`*). With older headers a driver that reports one of those IDs falls out of the `switch` to `gpu_info::IsMesa(vendorID)` below it, which is true only for Mesa's own vendor ID (*`0x10005`*), so the answer is the same `false` that the `switch` gives. Nothing else in `chromium/8195` needs newer headers, as the `vulkan` feature builds with the patch against the installed 1.4.363 headers.

On a version update, drop the patch when the `vulkan-headers` port is 1.4.367 or newer. Otherwise check whether it still applies and whether upstream has listed more IDs than the port's headers have (*the build fails as above*), and guard those as well.

## Testing the installed port

The port builds neither Dawn's nor tint's tests (*`DAWN_BUILD_TESTS` and `TINT_BUILD_TESTS` are off*), so a version is tested with consumers of the installed port: the two programs of `tests/dawn/`. `dawn-test` is the smoke test of the package (*every tint writer, and shader modules and compute pipelines on every adapter*), and `dawn-workaround-tests` runs upstream's regression tests of Dawn's driver workarounds, rewritten against the installed API, with `run-workaround-tests.py` running each of them with the workaround at its default, forced on and forced off. Both build from the registry with the preset, or against any install of the port with `CMAKE_PREFIX_PATH` (*see its `README.md`*), which is how two versions are compared.

### Feature sets

Install each set before and after the change, in classic mode with scratch roots and `--overlay-ports` (*the working tree's `ports/`, and `git archive HEAD ports` for the version before*). The sets that cover the port:

- `dawn[vulkan,glsl-writer,hlsl-writer,msl-writer,spv-writer]`, the `vulkan;all-writers` features of `tests/dawn/vcpkg.json`, which the workaround tests need
- plain `dawn`, the default features
- `dawn[core,skip-building-dawn,spv-reader,spv-writer,wgsl-reader,wgsl-writer,glsl-writer,hlsl-writer,msl-writer]`, tint only with every reader and writer
- `dawn` for `decovar-wasm32-emscripten-pthreads` (*with `--overlay-triplets=triplets`*), tint only as well

Then build `tests/dawn` against each install with `-DCMAKE_PREFIX_PATH=<scratch>/installed/<triplet>` (*and for WebAssembly with `-DCMAKE_TOOLCHAIN_FILE=toolchains/emscripten-pthreads.cmake` and `-DCMAKE_FIND_ROOT_PATH` set to the same folder, as the toolchain looks for packages only under the find root*), and run `dawn-test` (*under Node.js for WebAssembly*). Compare the installed `include/` of the two versions (*`diff -r`*) and check the exported targets as described in [installed targets](#installed-targets).

From 2026.11.29 to 2026.12.17 (*the `vulkan` set, 2026-12-21*) the installed files of `lib/` and `share/Dawn/` and the exported targets stayed the same, and the headers changed by additions only: `dawn::native::opengl::MakeGLCurrent()` in `dawn/native/OpenGLBackend.h`, new options of the tint writers (*all of them `false` by default*) and three new headers of the SPIR-V writer's `raise/` transforms, which came with the `[M160]` cherry-picks.

### The consumer

What `tests/dawn/src/workarounds/main.cpp` is built on, for changing it or for writing a consumer of another kind:

- only the installed headers and targets: `find_package(Dawn CONFIG REQUIRED)`, the targets of `usage` (*`dawn::dawncpp_headers`, `dawn::dawn_native`, `dawn::dawn_proc`*), C++20 (*see [C++20 in consuming projects](#c20-in-consuming-projects)*), and `-rdynamic`, which gives the frames of the consumer, the statically linked Dawn included, their names in a `backtrace_symbols_fd()` backtrace
- `dawnProcSetProcs(&dawn::native::GetProcs())` first, then a `dawn::native::Instance` and `EnumerateAdapters()` with `backendType` set to Vulkan. With the driver pinned (*`VK_DRIVER_FILES`*) there is exactly one adapter, and the consumer refuses to run otherwise, as with nothing pinned it gets lavapipe and the GPU. Lavapipe is a normal adapter (*vendor `mesa`, device `llvmpipe`, vendor ID `0x10005`, adapter type CPU*), with no `forceFallbackAdapter`
- an adapter creates one device only (*a second `CreateDevice()` fails with "adapter is 'consumed'"*), so run one device per process, or enumerate the adapters again for every device
- request `ShaderF16` when the adapter has it, as upstream's tests do, or their `f16` parts are skipped
- toggles go into a `wgpu::DawnTogglesDescriptor` (*`enabledToggles`/`disabledToggles`*) chained to the device descriptor. `dawn::native::Instance::GetToggleInfo()` tells whether the version knows a toggle, and `dawn::native::GetTogglesUsed(device)` whether it is on. A toggle that the version does not know is ignored without a message on either logging callback, so print what both functions say in every run
- logging: `dawn::native::DawnInstanceDescriptor::SetLoggingCallback()` in the instance descriptor, and `SetLoggingCallback()` on the device. The `dump_shaders` toggle sends the generated shaders to the device's callback: the WGSL as an info message, and the SPIR-V disassembly when Dawn was built with `DAWN_ENABLE_SPIRV_VALIDATION`, which is on with the Vulkan backend
- errors: `SetUncapturedErrorCallback()` and `SetDeviceLostCallback()` on the device descriptor, and a run with any of them fails
- read back with `CopyBufferToBuffer()` into a `MapRead` buffer and `MapAsync()` with `wgpu::CallbackMode::AllowProcessEvents`, then call `wgpuInstanceProcessEvents()` in a loop with a 1 ms sleep and a deadline, as lavapipe is slow. A test that reads nothing back waits for `OnSubmittedWorkDone()` the same way
- there is no `gdb` in the container, so a driver crash shows only in the backtrace of the consumer's `SIGSEGV` handler (*library and offset per frame; `libvulkan_lvp.so` is stripped*). When `/proc/sys/kernel/core_pattern` starts with `|`, the host kernel hands every crash dump to the host, where the container cannot remove it, which is why the runner turns core dumps off for every run

### Driver workaround tests

Many of Dawn's fixes are workarounds for driver bugs, behind toggles that Dawn turns on per vendor and driver version, and upstream adds a regression test to most of them, in `src/dawn/tests/end2end/`. Those of the Vulkan workarounds that apply on Linux are compute shaders with an expected result (*as of `chromium/8195`*), so `dawn-workaround-tests` has each of them as a case (*in `tests/dawn/src/workarounds/cases.cpp`, the list of cases is in its `README.md`*):

| Toggle | On by default for | CVE | Upstream tests |
|-|-|-|-|
| `vulkan_disguise_transpose_matrix_multiply` | Mesa before 27 (*`IsMesaDriver()`*) | CVE-2026-153232 | `ShaderMatrixLowering.cpp`: `TransposeTimesTranspose` |
| `polyfill_pow` | Qualcomm | CVE-2026-153241 | `PolyfillBuiltinSimpleTests.cpp`: `Pow`; `ShaderTests.cpp`: `PowZeroStepConstantFolding` |
| `vulkan_guard_control_flow_conditions` | Mali | CVE-2026-153134 | `ShaderTests.cpp`: `F16VectorCompareZeroBoolPhi`, `F16VectorCompareZeroBoolPhi_NegatedEarlyReturn`, `F16VectorCompareZeroU32Phi`, `F16VectorCompareZeroU32Phi_Switch` |
| `vulkan_fork_explicit_layout_matrix_structs` | PowerVR | CVE-2026-153324 | `ShaderTests.cpp`: `PrivateStructWithNullMatrixInitializer` |
| `enable_integer_range_analysis_in_robustness` | the default of Dawn's platform (*on*), and the fix forces it off on AMD Mesa | CVE-2026-153297 | `ShaderTests.cpp`: `ConstantStoreToStructArrayInUnreachableBranch` |
| `spirv_polyfill_float_negation`, `spirv_polyfill_float_abs` | AMD Mesa before 25.3 | CVE-2025-14765 | `PolyfillBuiltinSimpleTests.cpp`: `PolyfillFloatUnary` |

- the tests are found by the crbug IDs of the fixes and by the toggle names, in one pass over the tests in the source tarball that the install leaves in the download cache: `tar -xzf ~/.cache/vcpkg/downloads/dawn-<REF>.tar.gz --wildcards 'src/dawn/tests/*' --to-command='grep -nH --label="$TAR_FILENAME" -E "<crbug>|<toggle>|…" - || true'`. On an update, look for the tests of new workarounds the same way and add them as cases, and check that the toggles above still exist: a workaround that upstream drops takes its toggle along, as `f3b09eff` does with the AMD Mesa one (*see [which commit to use](#which-commit-to-use-for-a-new-version)*), and then its case goes as well
- run the runner with the same drivers on the builds against the install before and after the change, and diff the results. On a GPU it skips the runs that can crash the driver, unless it gets `--allow-gpu-crash`, which is for the user to decide, as a crash can hang or reset the GPU that drives the display
- 2026.12.17 against 2026.11.29 on 2026-12-21 (*x64-linux, lavapipe of Debian's Mesa 25.0.7 and the host's NVIDIA GPU, an RTX 2080 with driver 620.85.02*): with 2026.12.17 all 60 runs but one pass on both drivers, and lavapipe crashes in `matrix` with the toggle forced off (*`signal 11 in libvulkan_lvp.so`*), which is the driver bug that the toggle works around. 2026.11.29 crashes lavapipe in the default run of `matrix` already, and it knows none of the toggles of `matrix`, `pow`, `pow-zero-step`, the four `mali-*` cases and `powervr-private-struct` (*they came with the `[M160]` cherry-picks*), so their forced runs are skipped. The `radv-range-analysis` and `amd-float-unary` lines are the same for both versions. Nothing was skipped on the GPU, as none of its runs goes without a workaround that Dawn's gates apply there
