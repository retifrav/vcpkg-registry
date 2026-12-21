# Building ports in the container

Details behind "Building a port from the working tree" in `CLAUDE.md`.

## Why no registry rewrite is needed

In classic mode with the whole `ports/` as `--overlay-ports`, every port resolves from the working tree, including the host helpers `vcpkg-cmake`, `vcpkg-cmake-config` and `decovar-vcpkg-cmake`, which contain only local files. So vcpkg never contacts `retifrav/vcpkg-registry`, and only the upstream sources need network access. `--binarysource=clear` keeps the scratch builds out of the persistent binary cache in `~/.cache/vcpkg/archives`.

## Finding the orgs to rewrite

The orgs are in the working tree, so grep the portfiles of the port and of every port it pulls in (walk `dependencies` in `vcpkg.json`, including those of the features you enable):

```sh
rg -o --no-filename 'git@github\.com:([^/]+)/' -r '$1' ports/{curl,wolfssl,brotli,zlib,zstd,nghttp2,openssl}/portfile.cmake | sort -u
```

For the curl chain (curl, wolfssl, brotli, zlib, zstd, nghttp2, openssl) that gives `curl wolfSSL google madler facebook nghttp2 openssl`. An unused `insteadOf` entry does nothing, so adding one speculatively is harmless. A missing one fails well into the build, as `vcpkg_execute_required_process` → `git fetch … Error code: 128` inside `vcpkg_from_git`, with the org in the URL it tried.

`vcpkg_from_git` caches each fetched `REF` as `<port>-<REF>.tar.gz` in `~/.cache/vcpkg/downloads/`, which is in the mounted home and survives image rebuilds, and a cached `REF` needs no network at all.

## Measurements

- 2026-11-15: a full static `curl` 8.23.0 with wolfSSL, brotli, zlib and zstd on x64-linux took about a minute.
- 2026-11-16: `xxhash[tool]` with its source already cached took 1.3 s.
- 2026-11-30: `dawn` 2026.4.19#2 on x64-linux with 16 cores: a tint-only build (`skip-building-dawn`) took 2.4–3 min for the port itself, full Dawn with `vulkan` 6.2 min, the Emscripten (tint-only) build 3.8 min; dependencies (abseil, spirv-tools and the rest) add about 3 min once.
- 2026-11-30: `dawn` 2026.8.26 on x64-linux with 16 cores, port only: full Dawn with the default features 4.5 min, with `vulkan` and `glsl-writer` 5.4 min, tint-only with all the readers and writers 2.9 min, the Emscripten (tint-only) build 3.7 min; dependencies once per triplet: spirv-tools about 2 min, abseil 21–31 s.
- 2026-11-30: `dawn` 2026.11.29 on x64-linux with 16 cores, port only: full Dawn with the default features 5.2 min, with `vulkan` and all the writers 4.5 min (*the second build in the same buildtrees root*), tint-only with all the readers and writers 3.4 min, the Emscripten (tint-only) build 4.3 min; dependencies once per triplet: spirv-tools 2.1–2.2 min, abseil 25–41 s. The smoke test's Vulkan run found the host's GPU (*the container had `/dev/nvidia*` that day*), so it covered a real Vulkan adapter and not only the Null one.
- 2026-12-21: `dawn` 2026.12.17 on x64-linux with 16 cores: with `vulkan` and all the writers 7.5 min for the port, the first build of that source folder and so without ccache hits, and 10.8 min with its dependencies from an empty install root, all of it without network access (*see `ports/vcpkg-get-python-packages/_notes.md`*). Later builds in the same buildtrees root, where ccache hit on what they share with it: the default features 3.5 min, tint-only with all the readers and writers 36 s, the Emscripten (tint-only) build 3.7 min (*6.6 min with that triplet's dependencies*). 2026.11.29 with `vulkan` and all the writers took 7.6 min in another source folder, with a small curl build running for part of it. The container had the host's GPU that day, so `tests/dawn` ran on it as well as on lavapipe (*see "Testing the installed port" in `ports/dawn/_notes.md`*).
- 2026-12-03: `gdal` on x64-linux with 16 cores, with all of its dependencies in a fresh scratch tree: 3.13.1 took 5.2 min, 3.13.3 5.6 min static and 6 min as shared libraries (*`x64-linux-dynamic`*); `gdal` alone 3.1–3.3 min. A re-run at the same buildtrees root after a change in the portfile only took 17 s (*ccache*), and after a change in the patch it was a full build again. The same tree for `decovar-wasm32-emscripten` took 8.4 min, and `opencv[imgcodecs]` on top of the static tree 1.8 min. A consumer of the Emscripten build runs under Node when it is linked with `-sNODERAWFS=1`: it then reads and writes the container's file system, and the environment variables (*`GDAL_DATA`, `PROJ_DATA`*) reach it too. To find the wasm packages, its configure needs `-DCMAKE_FIND_ROOT_PATH=<scratch>/installed/<triplet>` next to `CMAKE_PREFIX_PATH`.

## Dawn and the X11 headers

Full Dawn (`dawn` without `skip-building-dawn`) on Linux needs `X11/Xlib-xcb.h` and `xcb/xcb.h` from the system (Debian's `libx11-xcb-dev` and `libxcb1-dev`), which Dawn includes with its default `DAWN_USE_X11=ON`. The image had only the core X11 headers earlier on 2026-11-30, and later that day it had both, so full Dawn builds here (verified with 2026.8.26, including `vulkan`). If a future image lacks them again, the port's patch stops at configure with `Dawn: DAWN_USE_X11 is enabled, but these X11 headers were not found`; then test everything else by building from a throw-away copy of the port that adds `-DDAWN_USE_X11=OFF`, given as the first `--overlay-ports`. tint-only and Emscripten builds of `dawn` do not need these headers. Since `chromium/7977` Dawn also enables Wayland support on Linux, which needs no Wayland headers (the image has none).

## What cannot be built here

`boringssl`: its portfile calls `vcpkg_find_acquire_program(NASM)`, which downloads only on Windows hosts, and the image has no `nasm`. Any feature that depends on it can only be tested host-side.

ARM-only code on the x86_64 hosts (*NEON paths such as what `gdal` compiles with `sse2neon`*): the container has the host's architecture, there is no ARM cross-compiler, and emsdk's clang has only the X86 and WebAssembly back ends (*`/opt/emsdk/upstream/bin/clang --print-targets`*). Such code builds on the arm64 (*macOS*) host. What can be checked on x86_64 is the CMake side of a non-x86 branch: configure the patched sources by hand with a toolchain file that only sets `CMAKE_SYSTEM_NAME`, `CMAKE_SYSTEM_PROCESSOR aarch64` and `CMAKE_CROSSCOMPILING OFF`, and with the scratch `installed/<triplet>` as `CMAKE_PREFIX_PATH` (*done for `gdal` 3.13.3 on 2026-12-03: `find_package(sse2neon)` and the include path of its compile check worked, and the check itself then stopped at the header's `#error` for a non-ARM compiler*).
