# dawn

<!-- MarkdownTOC -->

- [Smoke test](#smoke-test)
- [Driver workaround tests](#driver-workaround-tests)
- [Building and running](#building-and-running)
- [Testing the working tree](#testing-the-working-tree)
- [Testing an installed port](#testing-an-installed-port)
- [Running the driver workaround tests](#running-the-driver-workaround-tests)
    - [Comparing two versions](#comparing-two-versions)
    - [On a GPU](#on-a-gpu)
- [Cases](#cases)
    - [Adding a case](#adding-a-case)

<!-- /MarkdownTOC -->

Two consumers of the `dawn` port: `dawn-test`, a smoke test of the package, and `dawn-workaround-tests`, which runs upstream's regression tests of Dawn's driver workarounds through the Vulkan backend, together with `run-workaround-tests.py`, which runs every one of them on the Vulkan drivers that it is given. More on when they are used and on the results so far is in the "Testing the installed port" section of `ports/dawn/_notes.md`.

## Smoke test

`dawn-test` finds the package, links its Dawn and tint targets and runs the main paths through them, so it catches a broken package config, broken installed headers, missing libraries and missing tint pieces (*which otherwise only show up in a consuming project*). Every stage fails with its own exit code:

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

## Driver workaround tests

Dawn turns some of its workarounds for driver bugs on by itself, with toggles that it enables per vendor and driver version, and upstream adds a regression test to most of them. `dawn-workaround-tests` has those tests as cases (*see [Cases](#cases)*), rewritten against the installed API, and `run-workaround-tests.py` runs every case with the workaround at its default, forced on and forced off, on each driver. So it shows whether a version applies a workaround on a driver and whether the shader gives the right result either way, and two versions are compared by comparing their results.

It is built together with the smoke test whenever the package has Dawn's targets, but it needs the `vulkan` feature at runtime: without the Vulkan backend there is no Vulkan adapter, and every case fails with exit code `3`. It has been run on Linux only (*x86_64, on Mesa's lavapipe and on an NVIDIA GPU*). It should build on Windows as well, but without the crash backtraces, and on macOS there is no Vulkan driver for it to run on unless MoltenVK is set up.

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

## Testing an installed port

Any existing installation of the port works too, such as the scratch installs of two versions that are to be compared:

``` sh
$ cmake -S . -B ./build/some-version -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH=/path/to/installed/x64-linux
$ cmake --build ./build/some-version
```

That gives `./build/some-version/dawn-test`, and `./build/some-version/dawn-workaround-tests` for the runner's `--binary`.

## Running the driver workaround tests

The runner looks for `./install/vcpkg-default-triplet/bin/dawn-workaround-tests` by default, and another build is given with `--binary`. It needs the manifest (*`*.json`*) of every Vulkan driver to run on, which it gives to the Vulkan loader in `VK_DRIVER_FILES`, so that every run gets exactly one driver. On Linux it can list the manifests and the adapter that each of them gives:

``` sh
$ python ./run-workaround-tests.py --list-drivers
```

Mesa's drivers are in `/usr/share/vulkan/icd.d/` (*lavapipe, Mesa's CPU driver, is `lvp_icd.json`*), and the NVIDIA driver usually is `/etc/vulkan/icd.d/nvidia_icd.json` or `/usr/share/vulkan/icd.d/nvidia_icd.json`. Each driver is given a name for the results:

``` sh
$ python ./run-workaround-tests.py \
    --driver lavapipe=/usr/share/vulkan/icd.d/lvp_icd.json \
    --driver nvidia=/etc/vulkan/icd.d/nvidia_icd.json \
    --output ./results.txt --logs ./logs
```

Every case runs in a process of its own, because a driver crash ends the process. The result is a line per driver, case and mode, with the toggles as the device uses them and the values that the shader wrote, after a line with the adapter of each driver:

``` sh
# lavapipe adapter: mesa / llvmpipe (LLVM 19.1.7, 256 bits) (llvmpipe: Mesa 25.0.7-2+deb13u1 (LLVM 19.1.7) 0.0.1), vendor 0x10005, device 0x0, type cpu, f16 yes
lavapipe matrix default: vulkan_disguise_transpose_matrix_multiply=on -> PASS @0[90 190 120 260 150 330]
lavapipe matrix on: vulkan_disguise_transpose_matrix_multiply=on -> PASS @0[90 190 120 260 150 330]
lavapipe matrix off: CRASH signal 11 in libvulkan_lvp.so
```

A value that is not the expected one is marked with a `!`. `--logs` keeps the full output of every run, which for a crash has the backtrace. A case can also be run on its own, with one more toggle to enable as the last argument, such as `dump_shaders`, which prints the WGSL and the SPIR-V that Dawn makes of the shader:

``` sh
$ VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json ./install/vcpkg-default-triplet/bin/dawn-workaround-tests matrix on dump_shaders
```

### Comparing two versions

Run the runner with the same drivers on the builds of both versions and compare the results with `diff`. A line that differs means that the version changed a gate or a workaround, or that it does not know a toggle yet: forcing a toggle that the version does not know is skipped, as Dawn ignores such a toggle without a word, and the run would be the default one.

### On a GPU

A shader that crashes a driver can hang or reset a real GPU, which may also be driving the display. So on a GPU (*any adapter that is not a CPU one*) the runner does not go without a workaround when Dawn's own gate applies it on that driver, and makes no more runs of a case whose default run crashed or timed out. Those runs are listed as skipped, and `--allow-gpu-crash` makes them, at your own risk. The gates do not know a driver bug that is not fixed yet, so a version without a workaround can still crash an affected GPU in its default run.

Crashes are expected on lavapipe (*the `matrix` case with the toggle off, and in its default run with a version before 2026.12.17, which does not know the toggle yet*), and possibly on the other Mesa drivers older than 27, which share the code that the bug is in, but only lavapipe was tried. On Linux and macOS the runner turns core dumps off for every run, so that the expected crashes do not fill the system's crash dump storage.

## Cases

`dawn-workaround-tests --list` lists the cases. All of them are compute shaders with an expected result, taken from upstream's tests in `src/dawn/tests/end2end/` at `chromium/8195`:

| Case | Toggles | CVE | Upstream test |
|-|-|-|-|
| `matrix` | `vulkan_disguise_transpose_matrix_multiply` | CVE-2026-153232 | `ShaderMatrixLowering.cpp`: `TransposeTimesTranspose` |
| `pow` | `polyfill_pow` | CVE-2026-153241 | `PolyfillBuiltinSimpleTests.cpp`: `Pow` |
| `pow-zero-step` | `polyfill_pow` | CVE-2026-153241 | `ShaderTests.cpp`: `PowZeroStepConstantFolding` |
| `mali-bool-phi` | `vulkan_guard_control_flow_conditions` | CVE-2026-153134 | `ShaderTests.cpp`: `F16VectorCompareZeroBoolPhi` |
| `mali-bool-phi-negated` | `vulkan_guard_control_flow_conditions` | CVE-2026-153134 | `ShaderTests.cpp`: `F16VectorCompareZeroBoolPhi_NegatedEarlyReturn` |
| `mali-u32-phi` | `vulkan_guard_control_flow_conditions` | CVE-2026-153134 | `ShaderTests.cpp`: `F16VectorCompareZeroU32Phi` |
| `mali-u32-phi-switch` | `vulkan_guard_control_flow_conditions` | CVE-2026-153134 | `ShaderTests.cpp`: `F16VectorCompareZeroU32Phi_Switch` |
| `powervr-private-struct` | `vulkan_fork_explicit_layout_matrix_structs` | CVE-2026-153324 | `ShaderTests.cpp`: `PrivateStructWithNullMatrixInitializer` |
| `radv-range-analysis` | `enable_integer_range_analysis_in_robustness` | CVE-2026-153297 | `ShaderTests.cpp`: `ConstantStoreToStructArrayInUnreachableBranch` |
| `amd-float-unary` | `spirv_polyfill_float_negation`, `spirv_polyfill_float_abs` | CVE-2025-14765 | `PolyfillBuiltinSimpleTests.cpp`: `PolyfillFloatUnary` |

In all but one of them the workaround is the toggles turned on. In `radv-range-analysis` it is the toggle turned off, which is what upstream's fix does on AMD Mesa, so there the "on" run is the one with the optimisation that the driver bug is in.

### Adding a case

Upstream adds a regression test to most workarounds, and the crbug ID of the CVE or the name of the toggle finds it (*the recipe is in `ports/dawn/_notes.md`*). To add one, copy its shader, inputs and expected values into `src/workarounds/cases.cpp`, together with the toggles and whether the workaround is them turned on or off, and add the copyright line of the upstream file to the notice at the top of `src/workarounds/cases.cpp`, if it is not there yet. A test that renders instead of computing needs more than `src/workarounds/main.cpp` does at the moment.

When upstream drops a workaround, its toggle goes with it, and so does the case: `main` removes the toggles of `amd-float-unary` after `chromium/8195` (*`f3b09eff`, as the driver bug is fixed in Mesa 25.3*), so the case is to be removed when the port is updated to a `REF` that contains that commit.
