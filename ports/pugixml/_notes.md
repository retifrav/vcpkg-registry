# Maintainer notes

## Version

Upstream tags its releases as `vX.Y` (*`v1.16`*), which this registry versions as `X.Y.0` (*`1.16.0`*) - the missing component is padded with `0`, the same way as in `zlib`.

## Installation

Upstream's own `CMakeLists.txt` is not used (*it builds a shared and a static target side by side, with `pugixml::shared`, `pugixml::static` and `pugixml::pugixml` on top*), the port has its own one with one library, whose type follows `VCPKG_LIBRARY_LINKAGE`. The target is exported as `pugixml::pugixml`, the same as upstream's, with the CMake package config in `share/pugixml/`.

The headers are installed into `include/pugixml/`, so consumers include them as `<pugixml/pugixml.hpp>` (*upstream installs them right into `include/`*). The binaries are `pugixml` with the `d` debug postfix on every platform (*upstream has an optional `_d` postfix*).

A shared library gets `PUGIXML_API` defined as `__declspec(dllexport)` with MSVC and clang-cl, and as `__attribute__((visibility("default")))` with other compilers, as a `PRIVATE` definition. Consumers get no `__declspec(dllimport)`, the same as with upstream's build.

The library is compiled with C++17 (*`PRIVATE` `cxx_std_17`*), because `pugixml.hpp` enables the `std::string_view` overloads (*`PUGIXML_HAS_STRING_VIEW`*) when it sees C++17 or newer: a library compiled with an older standard would lack them, and a C++17 consumer would fail to link. Upstream's build defaults to C++17 for the same reason. Consumers are not forced to C++17.

The configuration options (*`PUGIXML_WCHAR_MODE`, `PUGIXML_COMPACT`, `PUGIXML_NO_XPATH`, `PUGIXML_NO_STL`, `PUGIXML_NO_EXCEPTIONS` and so on*) are not exposed, so all of them are at upstream's defaults. Should one of them ever become a feature, it has to be a `PUBLIC` compile definition of the target (*as upstream does with `PUGIXML_PUBLIC_DEFINITIONS`*), because the library and its consumers have to agree on it.

The pkg-config file, the Windows version resource (*`scripts/pugixml_dll.rc`*), the natvis file and the Apple framework variant are not ported.

## Dependents

`assimp` used to vendor pugixml 1.16 in `contrib/pugixml/` and uses this port instead since 6.0.6. Its copy was the original except for `pugiconfig.hpp`, where assimp defines `PUGIXML_API` to export pugixml's symbols from libassimp itself, which is not needed with pugixml as a separate library. assimp's installed `assimp/XmlParser.h` includes `<pugixml/pugixml.hpp>`, so pugixml is a public dependency of assimp.

## To check on every update

- new options and definitions in upstream's `CMakeLists.txt` and `src/pugiconfig.hpp`
- how `pugixml.hpp` detects `PUGIXML_HAS_STRING_VIEW`, and whether there are more such standard-dependent declarations
