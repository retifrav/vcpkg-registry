# Maintainer notes

## Installation

Upstream's own `CMakeLists.txt` is not used, the port has its own one.

The library is called `fast_float` everywhere upstream (*repository, project, header folder, C++ namespace*), but vcpkg does not accept an underscore in a port name, so the port is `fast-float` (*the same as Microsoft's port*).

The package, the target and the namespace are upstream's own: `find_package(FastFloat CONFIG REQUIRED)` and `FastFloat::fast_float`, with upstream's file names `FastFloatConfig.cmake` and `FastFloatConfigVersion.cmake`, so a consumer written for upstream's installation or for another package manager finds it unchanged. That makes three names in this port that are not the port name:

- the project is called `FastFloat`, because the common `Installing.cmake` names the package after the project. The config is therefore installed into `share/fastfloat/` (*the package name in lower case, with the files keeping upstream's case*) and not into `share/fast-float/`, where vcpkg puts the copyright, and `vcpkg_cmake_config_fixup()` gets `fastfloat` as its `PACKAGE_NAME`. `share/fast-float/` would not do anyway: CMake looks for `FastFloat` only in folders whose names start with it (*ignoring case*)
- the target is called `fast_float`, so it is listed in `PROJECT_TARGETS_TO_INSTALL`
- `PROJECT_NAMESPACE_FOR_PACKAGE` is `FastFloat`

The headers keep upstream's own path: they are installed into `include/fast_float/` (*`PROJECT_INCLUDES_NAME_FOR_PACKAGE`*), and consumers include `<fast_float/fast_float.h>`, as in upstream's documentation. That header includes the other ones from the same folder.

The target requires `cxx_std_11`, as upstream's does. Upstream's target also adds `/permissive-` to its MSVC consumers. The port does not: that option only makes the compiler stricter, so the headers do not need it, and a port should not change the compiler flags of what links to it.

## Dependents

`gdal` used to vendor fast_float 6.1.6 in `third_party/fast_float/` (*unmodified, apart from two Coverity annotations and a typo fix in a comment*) and uses this port instead since 3.13.3. It calls `fast_float::from_chars()` and `fast_float::from_chars_advanced()` with `fast_float::parse_options{fast_float::chars_format::general, <decimal point>}`.

When 9.0.0 was added, it was compared with that 6.1.6 copy through exactly those calls: 44.4 million results (*error code, number of consumed characters and the bits of the value*) for every string of up to 5 characters of `0123456789.-+eE`, for random doubles in the usual `printf()` formats, for long mantissas with extreme exponents and for halfway cases, with `.` and with `,` as the decimal point. All of them were identical.

## To check on every update

- the file list in `include/fast_float/` against `public_headers`
- the C++ standard upstream's target requires
- for a new major version, whether `parse_options` and `from_chars_advanced()` still have the signatures that `gdal` uses (*`port/cpl_strtod.cpp`, `ogr/ogr_wkb.cpp` and `ogr/ogrsf_frmts/geojson/ogrjsoncollectionstreamingparser.cpp` there*), and build `gdal`
