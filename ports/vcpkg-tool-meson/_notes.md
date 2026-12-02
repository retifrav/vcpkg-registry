# Maintainer notes

This port is a copy of Microsoft's `vcpkg-tool-meson`, last synced with microsoft/vcpkg `994a563f5f68` (*`1.12.1#2`, 2026-11-18*). The previous sync point, for `1.9.0`, was `75cabb002b38` (*`1.9.0#8`*).

## Differences from Microsoft's port

- Patch file names are numbered, and the scripts are in this registry's formatting (*4-space indentation, one argument per line where Microsoft has them in one line*). In `vcpkg_configure_meson.cmake` the differences are only whitespace (*no trailing spaces*), so `diff -w` against Microsoft's copy shows nothing.
- `homepage` is `https://mesonbuild.com/`, not the GitHub repository.
- Meson's license (*`COPYING`, the Apache-2.0 text from the root of Meson's repository*) is kept in this folder and installed from here next to vcpkg's `LICENSE.txt`, while Microsoft's portfile downloads it with `vcpkg_download_distfile()` from the tag's commit on every build. The copy here is the `1.12.1` one (*`70598bb7825f0f804fb31ec2795de5e79e7692a0`*), checked against the SHA512 in Microsoft's portfile.
- `006-cmake-find-package-config.patch` exists only here: it adds `CONFIG` to the two `find_package()` calls in `mesonbuild/dependencies/data/CMakeLists.txt`, which is what Meson runs for a `dependency(..., method : 'cmake')`. That way Meson finds this registry's ports through their installed CMake configs (*with this registry's package and target names, `zlib::zlib` and the like*) rather than through CMake's find modules, matching how the ports themselves find their dependencies in CONFIG mode. `mesa`'s `001-dependencies.patch` relies on it for zlib and zstd.
- `007-zlib-cmake-package-name.patch` exists only here too: it changes the CMake package name of Meson's built-in `zlib` dependency (*`mesonbuild/dependencies/dev.py`*) from `ZLIB` to `zlib`. With `006`, Meson would otherwise run `find_package(ZLIB CONFIG)`, which looks for `ZLIBConfig.cmake` or `zlib-config.cmake`, while this registry's zlib installs `zlibConfig.cmake`, so the lookup only worked on a case-insensitive filesystem (*Windows, and macOS by default*) and failed on Linux with `Dependency ZLIB not found`. It can't be fixed in a consumer's `meson.build` instead: Meson lower-cases the dependency name before looking up its built-in dependencies (*`mesonbuild/dependencies/detect.py`*), so any spelling of `dependency('zlib')` gets that hard-coded `ZLIB`, and `dependency()` has no keyword to override it. Meson's CMake script (*`mesonbuild/dependencies/data/CMakeLists.txt`*) checks both `<name>_FOUND` and the upper-cased `<NAME>_FOUND`, so nothing else needs to change. The patch assumes the zlib comes from this registry: an upstream-style `ZLIBConfig.cmake` would no longer be found on a case-sensitive filesystem.

Patch names in Microsoft's port:

| Here | Microsoft |
|------|-----------|
| `001-meson-intl.patch` | `meson-intl.patch` |
| `002-adjust-python-dep.patch` | `adjust-python-dep.patch` |
| `003-adjust-args.patch` | `adjust-args.patch` |
| `004-remove-pkgconfig-specialization.patch` | `remove-pkgconfig-specialization.patch` |
| `005-rc-args.patch` | `rc-args.patch` |
| `006-cmake-find-package-config.patch` | - |
| `007-zlib-cmake-package-name.patch` | - |

Until `1.12.1` the `005` slot held `005-meson-56879d5.patch` (*Microsoft's `meson-56879d5.diff`*), a backport of upstream Meson commit `56879d5` for `check_unused_options()` in `msetup.py`. Meson has had that fix since `1.9.1`, so it was dropped with `1.12.1`.

## Syncing with Microsoft's port

1. List Microsoft's commits since the sync point above: `https://api.github.com/repos/microsoft/vcpkg/commits?path=ports/vcpkg-tool-meson`. Some of them change only `versions/` or `vcpkg.json` (*port-version bumps*), and some are commits for other ports (*gstreamer and glib*) that also touch this one.
2. Diff each file at the sync point against Microsoft's `master`, rather than diffing the whole port against this one: the formatting differences would hide the real changes. `meson.template.in` in Microsoft's port has CRLF line endings, so strip `\r` before diffing.
3. Apply the `vcpkg_configure_meson.cmake` diff with `git apply --ignore-whitespace`, and take the rebased patches over under the names in the table above (*with `\r` stripped*).
4. Check that `006-cmake-find-package-config.patch` and `007-zlib-cmake-package-name.patch` still apply to the new Meson version: their contexts are the `find_package()` loop in `mesonbuild/dependencies/data/CMakeLists.txt` and `packages['zlib']` in `mesonbuild/dependencies/dev.py`. If Meson has added more built-in dependencies with upper-case CMake names (*`rg -n "from_dependency\('[A-Z]" mesonbuild/dependencies`*) that a port here looks up with `method : 'cmake'`, they need the same treatment.
5. Check `download_sha512` in `vcpkg-port-config.cmake` with `sha512sum` against `https://github.com/mesonbuild/meson/archive/<version>.tar.gz`, and compare `COPYING` here with the one at the tag's commit (*`git ls-remote https://github.com/mesonbuild/meson.git 'refs/tags/<version>^{}'`, then `diff <(curl -sS https://raw.githubusercontent.com/mesonbuild/meson/<commit>/COPYING) COPYING`*), replacing it if it changed. Microsoft's `vcpkg_download_distfile()` for it is not taken over.
6. Update the sync point at the top of this file.

`vcpkg_configure_meson.cmake` reads `VCPKG_DETECTED_CMAKE_<LANG>_COMPILER_FRONTEND_VARIANT` (*clang's GNU driver targeting MSVC*), which comes from this registry's `vcpkg-cmake-get-vars`. A future sync that reads other `VCPKG_DETECTED_*` variables needs them exported there too.

## Users

`mesa` is the only port in this registry built with Meson (*`rg -l vcpkg-tool-meson ports/*/vcpkg.json`*). Mesa states its minimum Meson version in `project(... meson_version : ...)` of its top-level `meson.build` (*`>= 1.5.0` as of Mesa `26.3.1`*).
