# Maintainer notes

## Source

This is Clipper 1 (*the `6.x` releases*) by Angus Johnson, whose library and package name is `polyclipping`. It is not Clipper2 (*`AngusJohnson/Clipper2` on GitHub*), which is a different library with a different API.

Clipper 1 has no Git repository: upstream has only an SVN repository and release archives on SourceForge, and `6.4.2` (*February 2017*) is the last release. So unlike the other ports in this registry it does not use `vcpkg_from_git`, but downloads the release archive with `vcpkg_download_distfile`, the same way as `sqlite`, with a mirror on `files.decovar.dev` as the second URL. The SHA512 is the same as in Microsoft's `polyclipping` port. The archive has no top-level directory (*`cpp/`, `C#/`, `Delphi/`, `Documentation/` and `License.txt` are right in its root*), hence `NO_REMOVE_ONE_LEVEL`.

## Installation

Upstream's own `cpp/CMakeLists.txt` is not used (*it forces a shared library and a `Release` build type, and installs a pkg-config file but no CMake package config*), the port has its own one in the root of the archive. The target is exported as `polyclipping::polyclipping`, with the CMake package config in `share/polyclipping/`, and the binaries are `polyclipping` with the `d` debug postfix, the same name as upstream's.

The header is installed into `include/polyclipping/`, as upstream does too, so consumers include `<polyclipping/clipper.hpp>`.

The library has no symbol export macros, so on Windows the port is static only.

`clipper.hpp` itself carries the configuration defines (*`use_int32`, `use_xyz`, `use_lines` and `use_deprecated`*), which change the types in the API. They stay as in the original header: only `use_lines` is enabled. Since they are in the header, the library and its consumers always agree on them.

## Dependents

`assimp` used to vendor Clipper 6.4.2 in `contrib/clipper/` and uses this port instead since 6.0.6, in the IFC importer. Its copy differed from the original only in fixes for compiler warnings (*an explicit `Int128::operator=`, two initialized variables, a renamed shadowing loop variable, `*e = {}` instead of `memset`*), and the license comment encoding.
