# Maintainer notes

## Installation

Upstream's own `CMakeLists.txt` is not used, as it is mostly about the tests, the benchmarks and the fuzzers, and the port has its own one.

Upstream's project, package, namespace and target are all `libdivide` (*`libdivideConfig.cmake` with `libdivide::libdivide`*). Here the port, the package, the namespace and the target are `divide` without the `lib`, as with `deflate` (*upstream's `libdeflate`*), so consumers do `find_package(divide CONFIG REQUIRED)` and link `divide::divide`. Upstream's names in the code stay as they are: the header is still `libdivide.h`, and the C++ namespace, the C functions and the macros are still `libdivide`, `libdivide_*` and `LIBDIVIDE_*`.

Upstream installs `libdivide.h` right into `include/`. Here it goes into `include/divide/`, as the headers of the other ports do, so consumers include `<divide/libdivide.h>`.

Only `libdivide.h` is installed, as upstream does. The other headers in the repository (*`constant_fast_div.h`, `s16_ldparams.h`, `u16_ldparams.h` and their `.hpp` variants*) are for Arduino/AVR, and `libdivide.h` does not include them.

The header is C99 as well as C++11, so the target has no compile features. Upstream's target has `cxx_alias_templates`, which is of no use to a C consumer.

## Dependents

`gdal` used to vendor libdivide in `third_party/libdivide/` and uses this port instead since 3.13.3. Its copy was upstream's commit `8f8dd49` (*2025-05-06, 18 commits after `v5.2.0`*) with one added line, a sanitizer annotation. It uses `libdivide::divider<uint16_t>` and `libdivide::divider<uint32_t>` in the VRT pixel functions (*and in the NITF driver, which the `gdal` port does not build*).

## To check on every update

- whether `libdivide.h` has started to include other headers from the repository, which would have to be added to `public_headers`
