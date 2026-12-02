# Maintainer notes

## Installation

Upstream's own `CMakeLists.txt` is not used, as it is mostly about the tests, the benchmark and the visualizer, and the port has its own one.

The port and the package are called `earcut`, without the `-hpp` of the repository name `earcut.hpp` (*and of Microsoft's port `earcut-hpp`*), as no other port has that name. The target is exported as `mapbox::earcut` (*upstream: `earcut_hpp::earcut_hpp`*), so consumers do `find_package(earcut CONFIG REQUIRED)` and link to `mapbox::earcut`. The namespace is the one of the header folder and of the C++ API (*`mapbox::earcut()`*), the same family-namespace pattern as `stb::image-resize` and `xz::lzma`. The target itself is called `earcut` like the project, so it needs no `PROJECT_TARGETS_TO_INSTALL`, and `PROJECT_NAMESPACE_FOR_PACKAGE` is `mapbox`.

The header keeps upstream's own path: it is installed into `include/mapbox/` (*`PROJECT_INCLUDES_NAME_FOR_PACKAGE`*), and consumers include it as `<mapbox/earcut.hpp>`, as in upstream's documentation.

The target requires `cxx_std_14`, because the header uses `std::make_unique` (*since `v3.x`*). Upstream builds its own tests with C++17, but the header does not need it.

## Dependents

`assimp` used to vendor `earcut.hpp` in `contrib/earcut-hpp/` (*unmodified, commit `7fa7aa3` from 2025-01-16, between `v2.2.4` and `v3.2.3`*) and uses this port instead since 6.0.6. It specializes `mapbox::util::nth<0/1, aiVector2D>` to feed its own vector type to `mapbox::earcut()`, so that customization point has to stay.

## To check on every update

- whether `mapbox::util::nth` is still the customization point for point types
- the C++ standard the header needs
