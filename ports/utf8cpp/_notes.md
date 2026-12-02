# Maintainer notes

## Installation

Upstream's own `CMakeLists.txt` is not used, the port has its own one. The port, the package and the target have upstream's own name `utf8cpp` (*not the repository's `utfcpp`, which is also the name of Microsoft's port of it*), so the target is exported as `utf8cpp::utf8cpp`, the same as upstream's, with the CMake package config in `share/utf8cpp/`.

The headers are installed into `include/utf8cpp/`, the same folder as upstream installs them into, but consumers include them with that folder, as `<utf8cpp/utf8.h>`: upstream's target puts `include/utf8cpp` itself into the include path, so with upstream's package it is just `<utf8.h>`. `utf8.h` includes the headers from the `utf8/` subfolder, so that subfolder is installed with `install(DIRECTORY)`, because `PUBLIC_HEADER` would put everything into one folder.

The library is header-only and works with any C++ standard from C++98 on (*`utf8.h` picks the API from `UTF_CPP_CPLUSPLUS`, which defaults to `__cplusplus`*), so the target has no compile features.

## Dependents

`assimp` used to vendor utf8cpp 3.2.3 in `contrib/utf8cpp/` (*unmodified*) and uses this port instead since 6.0.6. It needs only `utf8::utf16to8` and `utf8::utf32to8`.

## To check on every update

- the file list in `source/`: new headers in `source/utf8/` are picked up by `install(DIRECTORY)`, but a new top-level header would need to be added to `public_headers`
