# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

A personal vcpkg git registry (`retifrav/vcpkg-registry`), consumed through a `vcpkg-configuration.json` that pins a `baseline` commit. Many ports started from Microsoft's, but they deliberately differ in patching, package and target names and header paths, so a Microsoft port is a reference for upstream build quirks, never a drop-in replacement or the source of truth for what consumers here link against.

- `ports/<name>/`: `portfile.cmake`, `vcpkg.json`, patches, optional `usage` and `_notes.md`
- `versions/baseline.json` and `versions/<first-letter>-/<name>.json`: the version database, see below
- `triplets/decovar-*.cmake`: overlay triplets (Windows v141–v145 and ClangCL, iOS/macOS fat, Emscripten) that chainload `toolchains/*.cmake` via `${CMAKE_CURRENT_LIST_DIR}/../toolchains/`, so the two folders only work side by side
- `scripts/`: maintenance tools, documented in `scripts/README.md`; `scripts/boost/` generates the Boost ports
- `tests/<name>/`: consumer projects exercising ports; `examples/` are demos for the blog article linked from `README.md`, not tests

`README.md` and `scripts/README.md` keep a `<!-- MarkdownTOC -->` list that is not generated here, so update it by hand when adding or renaming a heading.

## Port conventions

- Sources come from `vcpkg_from_git` with a full 40-character commit hash as `REF` (no `vcpkg_from_github`, no tags). GitHub upstreams use the SSH form `git@github.com:<org>/<repo>.git` in every port; other hosts (googlesource, freedesktop GitLab, SourceForge) use HTTPS.
- The typical patch (`001-single-target-and-installation.patch`, `001-dependencies-and-installation.patch` and the like) replaces upstream's targets with exactly one library whose type follows `VCPKG_LIBRARY_LINKAGE`, and replaces upstream's installation with the shared `Installing.cmake` + `Config.cmake.in` from the host port `decovar-vcpkg-cmake`, which `portfile.cmake` copies into the source tree. `Installing.cmake` puts public headers into `include/<name>/` and namespaces the exported target when the patch sets `PROJECT_NAMESPACE_FOR_PACKAGE`; the comment at its top documents every variable it reads. `ports/zlib/_notes.md` lists every property such a patch has to keep across rebases, and is the model to follow.
- A patched source tree stays self-contained: after the patches and the `file(COPY)` calls of `portfile.cmake` it configures, builds and installs with plain `cmake` outside vcpkg, with nothing but its dependencies on `CMAKE_PREFIX_PATH`. The user requires that (2026-12-09; verified that day with `zlib`: the sources at its `REF`, the patch, the two copied files and the system CMake 3.31). That is why `Installing.cmake` and the template are copied into the tree and the project includes its own copy (`include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")`), so don't replace the copies with a path into the helper port (`CMAKE_MODULE_PATH` or a `-D` variable pointing into `share/decovar-vcpkg-cmake/`), although that would save the `file(COPY)` lines. Any other shared build file goes the same way: installed by the helper port, copied by the portfile. The module takes `Config.cmake.in` from its own folder and from nowhere else (`CMAKE_CURRENT_LIST_DIR`; the user chose that over a lookup with a fallback, 2026-12-09: "better to be explicit"), so a template beside the including `CMakeLists.txt` in another folder is ignored without a warning. So a portfile copies both files into one and the same folder (`build/cmake/lib` in `zstd`), one such pair serves every project of the tree (`yoctopuce` and its `yapi` both include the module from `Sources`), and a port's own template (`glew`) is copied beside the module instead of the common one.
- What `Installing.cmake` leaves to the port (a port's own `CMakeLists.txt` and a patch alike):
    - The targets declare the installed include folder themselves: `$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>` in `target_include_directories()`, with `include(GNUInstallDirs)` before it (right after `project()` in a port's own `CMakeLists.txt`). The module adds no include folder to the exported targets (it had `INCLUDES DESTINATION` before `decovar-vcpkg-cmake` 2026-12-09, and the user wants the folder exported once, by the port), and before `GNUInstallDirs` the variable is empty, as vcpkg passes only `CMAKE_INSTALL_LIBDIR` and `CMAKE_INSTALL_BINDIR`. Either mistake configures and builds without a warning and leaves the exported target without an include folder, so check the installed `<package>Targets.cmake`: `INTERFACE_INCLUDE_DIRECTORIES` has `${_IMPORT_PREFIX}/include` exactly once (and is absent for a library without public headers, as in `dotnet-system-data-sqlite`).
    - The packages that the installed config has to find go into `PROJECT_DEPENDENCIES_FOR_PACKAGE`, one list item per `find_dependency()` call, holding the arguments of that call: `list(APPEND PROJECT_DEPENDENCIES_FOR_PACKAGE "zlib CONFIG REQUIRED")` next to the `find_package()` call and under the same condition. A port ships its own `Config.cmake.in` only when its config needs more than `find_dependency()` calls (`glew`, for its `GLEW::GLEW` alias).
    - The common `Config.cmake.in` goes only with `Installing.cmake`. A port that installs with its own code has its own template or none.
    - A port that needs something the module got in a certain version (the lower-case folder, `PROJECT_NAME_FOR_PACKAGE`, `PROJECT_DEPENDENCIES_FOR_PACKAGE` and the template taken from beside the module are all from 2026-12-09) has a `version>=` with that version on `decovar-vcpkg-cmake`.
- Names of a port and of what it exports:
    - A port name has only lower-case letters, digits and dashes, never an underscore, also when upstream's name has one (`fast_float` is the port `fast-float`). vcpkg enforces this: `invalid character in port name (must be lowercase, digits, '-')`.
    - A CMake package name (what `find_package()` takes) is upstream's own, spelled exactly as upstream spells it, and so are the names of its config files: `find_package(GDAL CONFIG REQUIRED)` with `GDALConfig.cmake`, `FastFloat` with `FastFloatConfig.cmake`, `OpenCV` with `OpenCVConfig.cmake`. The port adds no alias under another name. The `lib` rule below is the one thing that overrides upstream's name.
    - Upstream's name takes priority over a consistent lower case for the sake of compatibility with the rest of the world. The same dependency can just as well come from another vcpkg registry (Microsoft's among them), from another package manager or from upstream's own installation, and a project's `find_package()` call has to work with any of them unchanged. A port that renames the package breaks that, and only on case-sensitive file systems, which hides the breakage: CMake matches the config file name exactly (`find_package(GDAL)` accepts `GDALConfig.cmake` or `gdal-config.cmake` and nothing else), so a `gdalConfig.cmake` fails `find_package(GDAL)` on Linux and is still found on Windows and macOS.
    - Lower case is still preferred wherever upstream leaves the choice to the port, as it keeps names predictable on case-sensitive file systems: in a name the port has to make up (see below), and in the folder of the package. CMake matches that folder by prefix and ignoring case, unlike the file name, so `share/gdal/GDALConfig.cmake` is found by `find_package(GDAL)` on a case-sensitive file system too (*verified with CMake 3.31 on 2026-12-03; Microsoft's `gdal` port has that layout*). Where the port picks the folder, it is the package name in lower case (`share/gdal/`, `share/opencv/`; a folder that does not start with the package name, such as `share/fast-float/` for `FastFloat`, is not searched), which also avoids two folders that differ only by case (`share/OpenCV/` next to vcpkg's `share/opencv/`). `Installing.cmake` does that by itself: it installs into `share/<package name in lower case>/` (`share/fastfloat/` with `FastFloatConfig.cmake` in it), so `vcpkg_cmake_config_fixup()` gets the lower-case name as `PACKAGE_NAME` and no `CONFIG_PATH`, or no arguments at all when that is the port name (`xxhash`, `rapidjson`). A port with its own installation code has to pick the lower-case folder in that code, because `vcpkg_cmake_config_fixup()` cannot rename a folder only by case: it copies `CONFIG_PATH` into `share/<PACKAGE_NAME>` and then deletes `CONFIG_PATH`, which on a case-insensitive file system is the same folder.
    - CMake target names and namespaces are upstream's own, exactly as upstream spells them, case and underscores included: `GDAL::GDAL`, `FastFloat::fast_float`, `PROJ::proj`. They are CMake identifiers that never reach the file system, so their case behaves the same on every platform, and a consumer links what upstream's documentation says. Lower-case names that older ports gave their targets on their own (`zlib::zlib`, `curl::curl`) stay as they are unless the user asks to change them back (`glew` got upstream's `GLEW::glew` back in 2.3.1#1). For `zlib` the user has said that its target and namespace are to get upstream's names back (`ZLIB::ZLIB`), as a task for another time, so don't take `zlib::zlib` as the model for a new port.
    - No port, package, namespace or target name starts or ends with `lib`, also when upstream's does; the `lib` is dropped and the rest is kept as upstream has it. So upstream's `libdivide::libdivide` from the package `libdivide` is the port `divide` with `find_package(divide CONFIG REQUIRED)` and `divide::divide`, `libdeflate` is `deflate` with `deflate::deflate`, and `libSRTP::srtp2` is `SRTP::srtp2`. Names inside the code are not touched: header files, C++ namespaces and function or macro prefixes stay upstream's (`<divide/libdivide.h>`, `libdivide::divider`, `libdeflate_*`).
    - The `lib` rule takes priority over upstream's names and so breaks the compatibility described above on purpose: a `find_package(libdivide)` written for another package manager does not find this registry's `divide`, and that is accepted. There is no technical reason for it. It is the user's choice: they dislike `lib` prefixes and suffixes, and those break the alphabetical sorting. So don't propose dropping the rule for the sake of compatibility.
    - `zlib` is the one exception so far, for two reasons: without the `lib` it would be `z`, and a name has to be at least remotely meaningful, never a single letter; and zlib is so common and widespread that its name is set in stone. Any other exception is the user's call, even when it seems to fit these reasons.
    - CMake names some variables after the name given to `find_package()` (`<name>_FOUND`, `<name>_VERSION`, `<name>_DIR`, `<name>_FIND_COMPONENTS`), so where a package name does differ from upstream's (the `lib` rule), a config template that reads or sets them has to be patched together with the name. Variables that a config sets by itself keep upstream's names (`OpenCV_LIBS`).
    - Every exported target has a namespace. When upstream's target has none, or upstream has no CMake project at all, the port adds one through `PROJECT_NAMESPACE_FOR_PACKAGE`.
    - A name that the port has to make up, because upstream has nothing to keep, follows the port name: lower-case with dashes, no underscores (`sse2neon::sse2neon`, `stb::image-resize`).
    - With `Installing.cmake` the package is named after `project()`, so the project is called like the package, also when that is not the port name (`sqlite` with the package `sqlite3`), and `vcpkg_cmake_config_fixup()` then needs `PACKAGE_NAME` (in lower case, see above). A project that has to keep another name sets `PROJECT_NAME_FOR_PACKAGE` to the package name and never overwrites `PROJECT_NAME` (`curl`, whose project stays upstream's `CURL`). A target that is not named like the package has to be listed in `PROJECT_TARGETS_TO_INSTALL` before `Installing.cmake` is included (`fast-float`, `stb-image-resize` and `xz` do that).
- Dependencies are found in CONFIG mode and linked by this registry's own target names (`sqlite::sqlite3`, `zlib::zlib`, not CMake's `SQLite::SQLite3`/`ZLIB::ZLIB`). Changing a port's exported package or target name therefore means updating the patches of its dependents (`rg -l '"name": "<port>"' ports/*/vcpkg.json`) in the same change, each with a `port-version` bump and a `version>=` on the renamed port with the first version that has the new name (as `tinygltf` and `assimp` got `"version>=": "2026.11.19"` on `stb` when its target became `stb::stb`).
- OpenSSL is no exception, although CMake ships a find module for it and the targets keep their `OpenSSL::SSL`/`OpenSSL::Crypto` names: a port looks for it with `find_package(OpenSSL CONFIG REQUIRED)`, and its installed config with `find_dependency(OpenSSL CONFIG REQUIRED)`. The plain form runs `FindOpenSSL.cmake` directly and never reads the port's config, so a consumer without the vcpkg toolchain links the release libraries in Debug (see `ports/openssl/_notes.md`). The lookup is there only when a port builds with OpenSSL: `cpp-http` has it under its `openssl` feature, and without that feature its installed config has none. Two plain lookups are left as they are, by the user's choice on 2026-11-26: `boost-mysql` (written into its config by `BoostInstall.cmake` from `boost-cmake`) and `aws-sdk-cpp` (its CRT submodule `aws-c-cal`, Linux only).
- No port calls `vcpkg_copy_pdbs()`: PDB files are of no interest in this registry. Don't add it to a new port, don't take it over when syncing a port with microsoft/vcpkg (nearly every port there has it), and don't restore it where it is missing.
- New patches are named `NNN-description.patch`; older ports still have unnumbered ones, renamed when the port is reworked anyway (as `xxhash` 0.8.4 did). vcpkg applies patches with `git apply --ignore-whitespace`, so check them the same way.
- `_notes.md` holds maintainer notes, often with items to re-check on every update (a workaround to drop once upstream fixes it, an upstream option list to compare). Read it before updating or patching that port and keep it current. It sits inside the port folder, so editing it changes the port's `git-tree` like any other file.
- `vcpkg.json` may use only the `version` scheme (strict `X.Y.Z`, no leading zeros) or `version-date`; upstream versions with fewer components are padded with `0` (zlib `v1.4` → `1.4.0`). `license` is an SPDX expression; dependency minimums use `version>=`.
- Files headed `# Automatically generated by scripts/boost/generate-ports.ps1` (the `boost-*` ports) are regenerated by that script (`pwsh` is in the image), not hand-edited. `ports/boost` is not one of them: it is a hand-made Windows-only port for prebuilt binaries.

## wolfSSL and curl

**Before changing the `wolfssl` or `curl` port, or chasing failures in `tests/curl/test-curl-tool.sh`, read `.claude/notes/wolfssl-curl-tls.md`.**

- A new wolfSSL define goes in as a CMake option if one exists, otherwise into `WOLFSSL_DEFINES_WITHOUT_OPTION` in the portfile. Never pass it as a raw C flag alone: flags don't reach the generated `wolfssl/options.h`, so consumers would compile against a different configuration than the library.
- On a wolfSSL update, diff the `add_option` defaults in its `CMakeLists.txt` against the previous version. The option descriptions are not reliable about defaults.
- badssl.com randomly resets any connection whose ClientHello spans more than one TCP segment, and with a post-quantum key share both back ends send about 1.5 KB. `badssl()` in the test script repeats those requests, so a reset there is never a reason to make the ClientHello smaller in a port.
- In the `wolfssl` port `WOLFSSL_MLKEM` and `WOLFSSL_CURVE25519` are unconditional and belong together, so don't turn either back into a feature. Without Curve25519 every server answers the ML-KEM key share with a HelloRetryRequest, and there is no post-quantum key exchange at all.
- `WOLFSSL_SESSIONCERTS` is unconditional too, so don't drop it to save memory: curl since 8.24.0 requires the peer's certificate after every handshake, and on a resumed session wolfSSL has it only with that option, so without it every resumed curl connection fails with exit `60`.

## Versions database

**Before running `add-new-version.py` or replacing a `git-tree` in place, read `.claude/notes/version-bookkeeping.md`.**

`scripts/check-versions-and-hashes.py` compares every manifest version against `versions/` and every `git-tree` against `git rev-parse HEAD:ports/<name>`, so it judges *committed* state. Every commit that touches `ports/<name>/` has to carry that port's matching `git-tree` too, otherwise consumers pinned to that commit build stale port files or fail to fetch the tree.

- New version: prepend an entry to `versions/<c>-/<name>.json` and update `versions/baseline.json`.
- Fix to an already pushed version (its commit is in `origin/master`, check with `git merge-base --is-ancestor <sha> origin/master`; the container cannot fetch, so that ref is as of the user's last host-side push or fetch): bump `port-version` and add a new entry.
- Fix to a version that is not pushed yet: replace its `git-tree` in place (as `ac856c6` did for curl 8.23.0). Doing that to a pushed version is the user's call, never a default.
- A `git-tree` replaced in place also reaches consumers pinned to an older baseline: vcpkg reads `baseline.json` at the pinned commit, but the versions files at the registry's `HEAD`. So the new tree has to work with the older versions of its dependencies, or name the newer one with `version>=` (which then raises it for the consumer's whole install).
- A baseline behind its manifest can be intentional (a version held back from the baseline); the checker lists those separately, and they are not failures.
- `baseline.json` is alphabetical; insert new entries in place.

`scripts/add-new-version.py --port-name X --port-version 1.2.3#4` writes both files in the house JSON format (4 spaces, opening braces on their own line). Before running it:

- It gets the `git-tree` of uncommitted changes by running `git add ports/X`, `git write-tree --prefix`, then `git reset ports/X` in the real index, which also unstages anything already staged there. Run it on a copy of the index: `cp .git/index <scratch>/index && GIT_INDEX_FILE=<scratch>/index python3 -I ./scripts/add-new-version.py …`, then delete the copy. For an in-place replacement, get the hash the same way: `GIT_INDEX_FILE=<copy> git add ports/X && GIT_INDEX_FILE=<copy> git write-tree --prefix=ports/X`.
- The `#N` suffix is mandatory, also for a plain new version: `3.6.5#0`, since a bare `3.6.5` is rejected with `incorrect port version format`.
- It cannot add a port that is missing from the baseline (exit code 9). For a new port, add the baseline entry by hand and run it with `--not-updating-baseline`, which still creates the versions file.
- `scripts/vcpkg-tools.json` (an empty tool list) exists so that `vcpkg x-add-version --vcpkg-root .` works as well; keep it.

## Commands

Python is externally managed in the container, so run the scripts with `uv` rather than the `pip install` from `scripts/README.md` (the packages are in the uv cache; the checker takes about 5 seconds):

```sh
uv run --no-project --with pandas --with pandera --with tabulate --with colorama python -I scripts/check-versions-and-hashes.py   # exit 1 lists the problematic ports
uv run --no-project --with license-expression python -I scripts/license-based-todos.py
python3 -I scripts/add-new-version.py --help   # stdlib only
```

`ruff check scripts/` picks up `ruff.toml` (Python 3.12 minimum). The older scripts are not ruff-clean (79 findings as of 2026-11-16, mostly typing-style `UP006`/`UP045`) and were never `ruff format`-ted, so judge a change by not adding findings, and don't reformat.

### Building a port from the working tree

**Before building a port here, read `.claude/notes/building-in-the-container.md`**: it covers how to find the orgs to rewrite and what cannot be built.

Classic mode with the whole `ports/` as overlay builds the working tree without involving the registry remote (verified with `xxhash[tool]` on x64-linux, 2026-11-16). Use `x64-linux` or `arm64-linux` according to `uname -m`:

```sh
vcpkg install '<port>[<features>]' --classic --binarysource=clear --overlay-ports=/workspace/ports --triplet x64-linux \
    --x-install-root=<scratch>/installed --x-buildtrees-root=<scratch>/buildtrees --x-packages-root=<scratch>/packages
```

Portfiles fetch upstream over SSH, which cannot work in the container. Prefix the command with one scoped `GIT_CONFIG_KEY_n='url.https://github.com/<org>/.insteadOf'` / `GIT_CONFIG_VALUE_n='git@github.com:<org>/'` pair per upstream org of the port and its dependencies, with `GIT_CONFIG_COUNT` to match. Never use a blanket `git@github.com:` rewrite (see the global `CLAUDE.md`). A `REF` fetched before is cached as a tarball in `~/.cache/vcpkg/downloads/` and needs no rewrite. Consume the result from a scratch project with `-DCMAKE_PREFIX_PATH=<scratch>/installed/<triplet>`. `boringssl` cannot be built here.

Ports that install Python packages with `x_vcpkg_get_python_packages()` (`dawn`, `tint`, `glad`, `mesa`) take them from `python-wheels/` in the download cache, and go to PyPI only for what is missing there, so with those wheels in place such a build needs no network either; see `ports/vcpkg-get-python-packages/_notes.md`.

### Tests

`tests/<name>/` share `tests/_common/CMakePresets.json` and `tests/_common/vcpkg-configuration.json` through symlinks. `cmake --preset vcpkg-default-triplet && cmake --build --preset vcpkg-default-triplet` configures, builds and installs into `install/<preset>/`. That configuration pins the registry to a pushed `baseline` over SSH, so these projects test the registry as of that commit, not the working tree; the baseline there gets bumped (`Tests: Updated baseline`) when they should pick up newer ports.

`tests/curl/test-curl-tool.sh -c <path-to-curl-tool>` checks a `curl[tool]` build against public services; it needs network access, and a single failing check should be re-run before blaming curl.

`tests/dawn/` builds two programs, the smoke test `dawn-test` and `dawn-workaround-tests`, which `tests/dawn/run-workaround-tests.py --binary <it> --driver <name>=<icd.json>` runs on each given Vulkan driver (`/usr/share/vulkan/icd.d/lvp_icd.json` is lavapipe, `/etc/vulkan/icd.d/nvidia_icd.json` an NVIDIA GPU when the container has one, check with `ls /dev/nvidia* /dev/dri`); compare two versions by diffing the results. On a GPU the runner skips the runs that can crash the driver, and running them with `--allow-gpu-crash` is the user's call, never a default, as a crash can hang or reset the GPU that drives the host's display.

## Commits

The user makes the commits, so leave changes in the working tree and propose subjects in the repository's format:

- `[name] new port`, `[name] version X.Y.Z`
- `[name][X.Y.Z] <what changed>` for a change within a version, `[name][X.Y.Z] port version N` when that change bumps `port-version`, `[name][X.Y.Z][N] <what changed>` for a further change to port-version N
- `Scripts: …`, `Tests: …`, `README: …` for everything else
