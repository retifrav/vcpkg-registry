# Maintainer notes

## Patch

`001-dependencies-and-installation.patch` keeps upstream's own target and installation (*not the common `Installing.cmake`*), and it has to keep these properties when it is rebased onto a new upstream version:

- the version comes from the portfile (*`ASSIMP_VERSION` cache variable, passed as `-DASSIMP_VERSION=${VERSION}`*), and `cmake_minimum_required()` is 3.28
- nothing overrides the compiler flags of the triplet: the MSVC block with `/Zi`, `/Od`, the PDB linker flags and `/source-charset:utf-8` is removed (*vcpkg's toolchains add `/utf-8` themselves*), and `ASSIMP_BUILD_USE_CCACHE` defaults to off
- every dependency is found in CONFIG mode and linked by this registry's target names: `zlib::zlib`, `zlib::minizip`, `RapidJSON`, `stb::stb`, `utf8cpp::utf8cpp`, `mapbox::earcut`, `pugixml::pugixml`, `poly2tri::poly2tri`, `polyclipping::polyclipping` and, with the `draco` feature, `draco::draco`. Their sources and include folders are gone from `code/CMakeLists.txt`, the `use_pkgconfig(UNZIP minizip)` lookup and `ASSIMP_BUILD_MINIZIP` too
- the includes use this registry's header paths: `<zlib/zlib.h>`, `<minizip/unzip.h>`, `<utf8cpp/utf8.h>`, `<mapbox/earcut.hpp>`, `<pugixml/pugixml.hpp>`, `<poly2tri/poly2tri.h>` and `<polyclipping/clipper.hpp>`. `include/assimp/ZipArchiveIOSystem.h` (*zlib*) and `include/assimp/XmlParser.h` (*pugixml*) are installed headers, so these two are public dependencies. The plain `target_link_libraries()` signature that upstream uses makes all of them transitive anyway
- `assimp-plain-config.cmake.in` has a `find_dependency()` for every one of them (*`draco` only with `ASSIMP_BUILD_DRACO`*) and drops upstream's `ASSIMP_*` variables
- the CMake package config goes to `share/assimp/` (*lower-case, like the port, the copyright and the config files themselves*), and `check_required_components()` gets the lower-case name. Up to 6.0.5 it was `share/Assimp/`, which made two folders differing only by case on Linux
- `P2T_STATIC_EXPORTS` is not defined for the assimp target any more, it comes from `poly2tri::poly2tri` when poly2tri is static
- `contrib/` keeps being included privately (*`../contrib`*), for the vendored libraries that stay (*`<Open3DGC/...>`, `<openddlparser/...>`*)
- no `assimp.pc` pkg-config file, and no Windows block at the end of the top-level `CMakeLists.txt` that copies the binaries into `bin64/`/`lib64/` and so on

The library keeps upstream's binary names, so with MSVC that is `assimp-vc14x-mt.lib`/`assimp-vc14x-mtd.lib` (*`LIBRARY_SUFFIX`*), and `libassimp.a`/`libassimpd.a` elsewhere. The `d` debug postfix comes from upstream's `ASSIMP_INJECT_DEBUG_POSTFIX`.

`portfile.cmake` sets `ASSIMP_IGNORE_GIT_HASH`. Without it upstream runs `git rev-parse` in the source folder, which is not a repository, so git walks up the tree. With buildtrees in a git checkout, which `$VCPKG_ROOT/buildtrees` is by default, the commit and branch of that repository (*vcpkg's own*) ended up in `aiGetVersionRevision()` and `aiGetBranchName()`. Now they are `0` and empty.

6.0.6 added `add_compile_options(-Wunsafe-buffer-usage)` for Clang at the very top of `CMakeLists.txt`. It is not patched, because it comes before `project()`, where `CMAKE_CXX_COMPILER_ID` is not set yet, so it never applies (*checked with the Emscripten build of 6.0.6*). Should upstream move it below `project()`, remove it in the patch: it floods every Clang build (*Apple, Emscripten, clang-cl*) with warnings.

## Features

`all-importers` (*default*) and `all-exporters` set upstream's `ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT` and `ASSIMP_BUILD_ALL_EXPORTERS_BY_DEFAULT`. Upstream's `ADD_ASSIMP_IMPORTER`/`ADD_ASSIMP_EXPORTER` macros still disable a format whose `ASSIMP_BUILD_<FORMAT>_IMPORTER`/`_EXPORTER` is defined and false, even with these set, and `vcpkg_check_features()` passes `-D…=OFF` for every feature that is not selected. So with `all-importers` the portfile filters the `=OFF` importer options out of `FEATURE_OPTIONS`, and the same for exporters with `all-exporters`. Up to 6.0.5 that filter was missing, and a default install had no 3DS, COLLADA, DXF, FBX, glTF, IFC, OBJ, PLY, STL or 3MF importer, and no exporters at all.

Without `all-importers`/`all-exporters` only the selected `importer-*`/`exporter-*` formats are built. Next to them the per-format features make no difference, except for formats that upstream keeps off by default (*the M3D importer and exporter, USD, VRML*): an `=ON` is still passed, so `exporter-m3d` works with `all-exporters` too.

A default install therefore has all importers that upstream enables by default and no exporters (*`all-exporters` is not a default feature*).

The Draco feature was called `with-draco` up to 6.0.5. It is `draco` since 6.0.6, as in Microsoft's port.

## Dependencies

Vendored libraries in `contrib/`, as of 6.0.6:

| folder | what it is | modified by assimp | port |
|---|---|---|---|
| `draco`, `rapidjson`, `stb`, `zlib` | | | `draco`, `rapidjson`, `stb`, `zlib` |
| `unzip` | zlib 1.3.1's `contrib/minizip` | no | `minizip` (*1.4.0, the zlib port's commit*) |
| `utf8cpp` | utf8cpp 3.2.3 | no | `utf8cpp` (*5.0.0*) |
| `earcut-hpp` | mapbox/earcut.hpp `7fa7aa3` (*2025-01-16*) | no | `earcut` (*3.2.4*) |
| `pugixml` | pugixml 1.16 | `pugiconfig.hpp` only (*exports pugixml's symbols from libassimp*) | `pugixml` |
| `poly2tri` | jhasse/poly2tri `bb4e20f` (*2023-12-22*) | the export macros in `dll_symbol.h` and `shapes.h` only | `poly2tri` |
| `clipper` | Clipper 6.4.2 | warning fixes only | `polyclipping` |
| `openddlparser` | kimkulling/openddl-parser (*closest: `e981023`, 2024-12-16*) | yes, bounds checks in `OpenDDLParser.cpp` and more | none, stays vendored |
| `zip` | kuba--/zip (*closest: `v0.3.1`*), with its own `miniz.h` | yes | none, stays vendored. Compiled only with the 3MF exporter |
| `Open3DGC` | Open 3D Graphics Compression, no maintained upstream | | none, stays vendored |

The modifications in `pugixml`, `poly2tri` and `clipper` concern only symbol export and compiler warnings, so these copies could be replaced by the original libraries (*the user's decision, 2026-12-02*).

Not vendored but cloned at configure time: `meshlab` (*VRML importer*) and `tinyusdz` (*USD importer*), both off by default and not exposed as features. `googletest` is only for the tests, which are not built, and `android-cmake` is a toolchain.

The glTF importer uses Open3DGC compression only where upstream's `FindRT` finds librt, or on Windows, so not on macOS, iOS or Emscripten. That is upstream's logic (*Microsoft's port forces it on*), and the glTF 1.0 Open3DGC extension is rarely used.

## Upstream limitations

Found while testing 6.0.6, not caused by the port:

- `Assimp::ZipArchiveIOSystem` is declared without `ASSIMP_API`, and upstream compiles with `-fvisibility=hidden` on GCC and Clang, so a shared libassimp does not export it. A consumer of a shared library cannot use `<assimp/ZipArchiveIOSystem.h>`, only a static one can
- the 3MF exporter writes its archive with kuba zip directly to the file system (*`zip_open()` on the path*), bypassing the `IOSystem`. So `Exporter::ExportToBlob()` does not work for `3mf`: it fails and leaves a file called `$blobfile` in the current directory. `Exporter::Export()` to a path works
- UTF-16 text files do not work in the importers that call `BaseImporter::ConvertToUTF8()` (*X, Ogre materials*). The X importer reads a file into a buffer one byte longer than the file, so a UTF-16 file always fails the even-size check (*"Not valid UTF-16 LE"*). Past that check, the UTF-16 LE branch would convert byte by byte into a local vector, which it then discards. 6.0.5 has the same code, so it is unrelated to using the `utf8cpp` port

## To check on every update

- new folders in `contrib/`, and whether the ones that stay vendored are still modified. For example, take the version from the copy and compare with `diff -rw <original> contrib/<folder>` against a checkout of the original at the closest commit. For the unvendored ones, check that assimp has not started depending on modifications of its own copy (*the history of `contrib/<folder>` in assimp's repository is a quick tell*)
- new `#include`s of the unvendored libraries in `code/` and `include/` (*`rg -n 'contrib/|"utf8.h"|<unzip.h>|<pugixml.hpp>|zlib.h' code include`*)
- upstream's list of importers and exporters (*`ADD_ASSIMP_IMPORTER`/`ADD_ASSIMP_EXPORTER` in `code/CMakeLists.txt`*) and the options at the top of `CMakeLists.txt`, compared with the features
- whether the `-Wunsafe-buffer-usage` block is still before `project()`
