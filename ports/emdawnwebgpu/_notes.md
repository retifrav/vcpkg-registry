# Maintainer notes

<!-- MarkdownTOC -->

- [Why this port exists](#why-this-port-exists)
- [Version](#version)
- [Installed files](#installed-files)
- [License](#license)

<!-- /MarkdownTOC -->

## Why this port exists

The emdawnwebgpu is Dawn's implementation of `webgpu.h` and of the Dawn-style `webgpu_cpp.h` for Emscripten, on top of the browser's WebGPU JavaScript API. It does not use the Dawn library (*in a browser WebGPU is implemented by the browser*), and it is what any Emscripten program that uses WebGPU needs, with or without tint: Emscripten has no WebGPU bindings of its own any more (*`-sUSE_WEBGPU` is gone in Emscripten 6*). Dear ImGui's WebGPU example for Emscripten, for instance, uses it and neither Dawn nor tint.

Emscripten's built-in `--use-port=emdawnwebgpu` is a "remote" port: `tools/ports/emdawnwebgpu.py` holds only the URL and the SHA512 of a release package on GitHub, which emcc downloads into its cache (*`cache/ports/emdawnwebgpu/`*) the first time it compiles anything with that option, because the headers are in the package. So the download happens in the middle of the build, not at configure time, and without access to GitHub the first compile fails with `failed to download port "emdawnwebgpu"` after four attempts of 30 seconds each. It happens again with every emsdk that pins another release.

This port downloads the same package at install time, and its `emdawnwebgpu::emdawnwebgpu` target passes emcc `--use-port=<path>/emdawnwebgpu.port.py`, the "local" port that comes in the package, which needs no network. On 2026-12-10, with Emscripten 6.0.13, the network blocked and an empty `EM_PORTS` folder, a CMake project linking the target compiled and linked a `<webgpu/webgpu_cpp.h>` program for both `decovar-wasm32-emscripten` and `decovar-wasm32-emscripten-pthreads`, emcc never created anything in `EM_PORTS`, and `wgpu::CreateInstance()` returned an instance under Node, while `--use-port=emdawnwebgpu` failed to download.

It is a port of its own rather than a part of `dawn`, because the two are versioned from different sources (*see below*), and a new package in the `dawn` port would change the ABI of every `dawn` build, so all of Dawn and tint would be rebuilt on every platform for a file that only Emscripten uses. Microsoft's `dawn` port does contain it, but that port is versioned by Dawn's release tags, so its native sources and this package come from the same release.

The package has generated headers and JavaScript files, which are not in Dawn's repository (*it is made by Dawn's `.github/workflows/package-emdawnwebgpu.sh`*), so unlike most of the ports it does not come from `vcpkg_from_git()` with a commit hash: it is downloaded with `vcpkg_download_distfile()` from the GitHub release and, when that fails, from a copy on `files.decovar.dev` (*as `icu` does*). The copy is `public/packages/emdawnwebgpu/<release tag>/src/emdawnwebgpu_pkg-<release tag>.zip`, so a new release is to be uploaded there as well (*on 2026-12-10 both URLs served the file with the expected `SHA512`, and with the first URL broken vcpkg got the file from the second one*).

## Version

Upstream has no version numbers, only release tags with the date and the time of the release (*`v20260423.175430`*), which do not fit `X.Y.Z`, so the port version is the date of the tag as `YYYY.M.D` (*`2026.4.23`*), as with `dawn` and `tint`, and the whole tag is `RELEASE_TAG` in `portfile.cmake`. A later release from the same day would be a `port-version` bump. The user chose this on 2026-12-10 over taking the version of Emscripten: most emsdk updates keep the same pin (*see the table below*), so a port versioned like Emscripten would either get new versions with identical contents or stop matching the emsdk, and it would have no version for a Dawn release that no Emscripten pins.

The release to take is the one that Emscripten itself pins for its own `--use-port=emdawnwebgpu`: the release tag in `tools/ports/emdawnwebgpu.py` of the Emscripten that the consumers build with (*`$EMSDK/upstream/emscripten/` in an emsdk*). The package README warns that it may not work with older Emscripten releases, so a newer release can need a newer emsdk, and the pinned one is the combination that Emscripten ships. The `SHA512` in that file is the same as the one of the zip, which is a quick check of an update.

The portfile enforces that and fails otherwise, which the user chose over a warning (*2026-12-10*). It takes the C++ compiler of the build from `vcpkg_cmake_get_vars()`, which is `em++` in the root of whichever Emscripten the toolchain of the triplet uses, and reads the tag from `tools/ports/emdawnwebgpu.py` there: `_VERSION` since Emscripten 4.0.16, `TAG` in 4.0.10-4.0.15. It also fails when it finds neither, so a future rename has to be added to its regular expression. The pin changes only with an emsdk update, so the failure can only come with one, and then either the port moves to the new pin or the emsdk stays where it was.

The check runs only when the package is built. vcpkg puts the compiler into the ABI only as the hashes of the `emcc` and `em++` files, which are generic launcher scripts (*byte-identical to each other in Emscripten 6.0.13*), so an emsdk update normally changes the ABI of no package for an Emscripten triplet, and a binary cache can restore a package built with the previous emsdk without running the check.

Pinned releases, read on 2026-12-10 from `tools/ports/emdawnwebgpu.py` at every release tag of Emscripten since the port appeared:

| Emscripten | emdawnwebgpu |
|-|-|
| 4.0.10 - 4.0.12 | `v20250531.224602` |
| 4.0.13 - 4.0.15 | `v20250807.221415` |
| 4.0.16 | `v20250926.144300` |
| 4.0.17 - 5.0.7 | `v20251002.162335` |
| 6.0.0 - 6.0.13 | `v20260423.175430` |

Dawn publishes a release nearly every day (*the latest 100 span 2026-03-27 to 2026-12-09*), so the pinned one is usually months behind.

The package is built from Dawn's `main` (*`VERSION.txt` names the revision, `31e25af254ab572c77054edec4946d2244e184dd` for `v20260423.175430`*), and it is unrelated to the `chromium/*` commit of the `dawn` port, which builds only tint for Emscripten.

## Installed files

The package is installed unmodified into `share/emdawnwebgpu/`, without its two `LICENSE` files, which become the `copyright`, and next to it the config with the target. `emdawnwebgpu.port.py` finds the headers and the sources relative to itself, so it needs no patch (*Microsoft's `dawn` port installs the headers into `include/` instead and patches the paths in the port file*), and from `--use-port` emcc adds both include folders of the package with `-isystem` itself. In `include/` the headers would be in the include path of every target that links any package of the installed tree, with or without this target, so the portfile enables `VCPKG_POLICY_EMPTY_INCLUDE_FOLDER` instead.

Nothing is compiled when the port is installed. emcc compiles `webgpu.cpp` when it links a program, into `libemdawnwebgpu-<hash>-O<level>[-shared_memory].a` in its own cache: the hash is taken from the contents of the port file, of `webgpu.cpp` and of the C headers (*not from their paths*), and the level and the `-shared_memory` suffix from the link options, so the same installed package serves builds with and without `-pthread`.

When emcc loads the port file, Python writes `__pycache__/emdawnwebgpu.port.cpython-<version>.pyc` next to it, into the installed tree. That is harmless: on 2026-12-10 `vcpkg remove` removed the package without a warning and left only that folder behind, and installing the package again over it worked without a conflict.

## License

Dawn's files (*the headers and the port file*) are under BSD-3-Clause, `webgpu.cpp` and `webgpu-externs.js` are under Emscripten's license, which is MIT or NCSA (*the `LICENSE` in `webgpu/src/` has both texts*), and `library_webgpu.js` names `SPDX-License-Identifier: MIT` alone, hence `BSD-3-Clause AND MIT AND (MIT OR NCSA)`. The three generated JavaScript files have no header.
