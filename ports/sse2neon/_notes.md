# Maintainer notes

## Installation

Upstream has no CMake project (*a `Makefile` for its tests and Visual Studio project files*), so the port has its own `CMakeLists.txt`. The port, the package and the target are called `sse2neon`, so the target is exported as `sse2neon::sse2neon`, and the only header is installed into `include/sse2neon/`, so consumers include `<sse2neon/sse2neon.h>`.

The header is C as well as C++, so the target has no compile features.

The port installs on every platform, although the header is of use only on ARM: on any other architecture including it stops the compilation with `#error`. So a consumer has to guard the include itself, as it would with upstream's header.

## Dependents

`gdal` used to vendor `sse2neon.h` in `gcore/` (*unmodified `v1.9.1`*) and uses this port instead since 3.13.3. It includes the header only when it builds with its ARM NEON optimizations (*`GDAL_ENABLE_ARM_NEON_OPTIMIZATIONS`, which upstream enables when the header compiles*), so on x86_64 nothing of this port ends up in GDAL.
