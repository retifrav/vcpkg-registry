# dawn

A smoke test of the `dawn` port. It finds the package, links its Dawn and tint targets and runs the main paths through them, so it catches a broken package config, broken installed headers, missing libraries and missing tint pieces (*which otherwise only show up in a consuming project*). Every stage fails with its own exit code:

| Exit code | Stage |
|-|-|
| `1` | a compute shader is assembled from SPIR-V text with SPIRV-Tools and validated |
| `2`, `3` | tint converts it to WGSL (*`spv-reader` and `wgsl-writer`, the default features*) |
| `4` | every other tint writer the package has (*SPIR-V, GLSL, HLSL, MSL*) generates its language from the same shader, with the bindings from `tint::GenerateBindings()` of `dawn::tint_api_helpers` (*except for GLSL, which has a helper of its own that the package does not install*), and the generated SPIR-V is validated too |
| `5`–`9` | on every adapter Dawn finds, a device, shader modules from both WGSL and SPIR-V and a compute pipeline from each are created, which makes Dawn call the tint writer of that adapter's backend; the Null adapter is required, so it works without a GPU too |

An internal compiler error in tint does not return any of these, it aborts the process (*exit code `132` on Linux*), after printing the assertion that failed.

Dawn is tested only when the package has its targets, so not with the `skip-building-dawn` feature and not for WebAssembly.

The `vcpkg.json` has two features for testing more of the port:

- `vulkan`: Dawn with the Vulkan backend, which is not a default feature on any platform
- `all-writers`: tint with every writer, including those that Dawn does not use on that platform (*on Linux the defaults have none of them*)

## Building and running

``` sh
$ cd /path/to/vcpkg-registry/tests/dawn/

$ cmake --preset vcpkg-default-triplet
$ cmake --build --preset vcpkg-default-triplet
$ ./install/vcpkg-default-triplet/bin/dawn-test
```

With the features:

``` sh
$ cmake --preset vcpkg-default-triplet -DVCPKG_MANIFEST_FEATURES="vulkan;all-writers"
```

The presets build Release only. The Debug configuration (*which links the libraries with the `d` postfix*) can reuse the packages that the Release one has installed:

``` sh
$ cmake --preset vcpkg-default-triplet -B ./build/debug -DCMAKE_BUILD_TYPE=Debug \
    -DVCPKG_MANIFEST_INSTALL=OFF -DVCPKG_INSTALLED_DIR="$(pwd)/build/vcpkg-default-triplet/vcpkg_installed"
$ cmake --build ./build/debug
$ ./build/debug/dawn-testd
```

For WebAssembly (*only tint, see above*), run the result with Node.js, for example the one from emsdk:

``` sh
$ cmake --preset webassembly-pthreads
$ cmake --build --preset webassembly-pthreads
$ node ./install/webassembly-pthreads/bin/dawn-test.js
```

## Testing the working tree

`vcpkg-configuration.json` pins the registry to a pushed `baseline`, so by default this tests the ports as of that commit. To test the ports from the working tree instead, add them as overlay ports:

``` sh
$ cmake --preset vcpkg-default-triplet -DVCPKG_OVERLAY_PORTS="$(pwd)/../../ports"
```
