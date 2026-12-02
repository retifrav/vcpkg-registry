# Maintainer notes

## Version

The source is the `jhasse/poly2tri` fork (*Microsoft's port of it is called `jhasse-poly2tri`, to tell it apart from their older `poly2tri` port of the original Google Code project, which this registry does not have*). It has no tags, so the port follows `master` and is versioned by the date of the pinned commit (*`2026.10.20` for `4732e46`, committed on 2026-10-20*).

## Installation

Upstream's own `CMakeLists.txt` is not used, as it installs nothing, the port has its own one. It compiles the same sources, with the same wildcards (*`poly2tri/common/*.cc` and `poly2tri/sweep/*.cc`*) and with C++14 as upstream. The target is exported as `poly2tri::poly2tri`, with the CMake package config in `share/poly2tri/`, and the binaries are `poly2tri` with the `d` debug postfix.

The headers are installed into `include/poly2tri/` with their `common/` and `sweep/` subfolders (*with `install(DIRECTORY)`, because `PUBLIC_HEADER` would flatten them, and they include each other by relative paths*), so consumers include `<poly2tri/poly2tri.h>`.

The symbol visibility is handled as in upstream's build, through `poly2tri/common/dll_symbol.h`: a shared library is compiled with `P2T_SHARED_EXPORTS` (*`PRIVATE`*), so its consumers get `__declspec(dllimport)` on Windows, and a static library has `P2T_STATIC_EXPORTS` as a `PUBLIC` definition, so that its consumers do not expect a DLL.

## Dependents

`assimp` used to vendor poly2tri in `contrib/poly2tri/` (*commit `bb4e20f` from 2023-12-22*) and uses this port instead since 6.0.6, in the IFC and Blender importers. The vendored copy differed from the original only in `dll_symbol.h` and `shapes.h`, where assimp adapted the export macros to building poly2tri into libassimp. For that reason assimp no longer defines `P2T_STATIC_EXPORTS` itself, it comes from this port's target.

## To check on every update

- new source folders in upstream's `CMakeLists.txt` (*the wildcards would miss them*)
- the macros in `poly2tri/common/dll_symbol.h`
