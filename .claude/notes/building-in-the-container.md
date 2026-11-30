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

## Dawn and the X11 headers

Full Dawn (`dawn` without `skip-building-dawn`) on Linux needs `X11/Xlib-xcb.h` and `xcb/xcb.h` from the system (Debian's `libx11-xcb-dev` and `libxcb1-dev`), which Dawn includes with its default `DAWN_USE_X11=ON`. The image had only the core X11 headers earlier on 2026-11-30, and later that day it had both, so full Dawn builds here (verified with 2026.8.26, including `vulkan`). If a future image lacks them again, the port's patch stops at configure with `Dawn: DAWN_USE_X11 is enabled, but these X11 headers were not found`; then test everything else by building from a throw-away copy of the port that adds `-DDAWN_USE_X11=OFF`, given as the first `--overlay-ports`. tint-only and Emscripten builds of `dawn` do not need these headers. Since `chromium/7977` Dawn also enables Wayland support on Linux, which needs no Wayland headers (the image has none).

## What cannot be built here

`boringssl`: its portfile calls `vcpkg_find_acquire_program(NASM)`, which downloads only on Windows hosts, and the image has no `nasm`. Any feature that depends on it can only be tested host-side.
