# Maintainer notes

At the moment this port is used only for getting the SpirvToDxil library (*the `spirv-to-dxil` default feature*). No Gallium or Vulkan drivers are built (*`-Dgallium-drivers=[]` and `-Dvulkan-drivers=[]`*), and neither are other features (*`opengl`, `gles1`, `gles2`, `egl`*).

LLVM is always disabled (*`-Dllvm=disabled`*), and the port has no `llvm` feature - unlike the upstream microsoft/vcpkg port, which has one and on Windows always builds with LLVM. So an `"llvm" IN_LIST FEATURES` condition taken over from there would never be true here.

There is no `offscreen` feature (*OSMesa*) either: as of `26.3.1` Mesa's `meson.options` has no `osmesa` option, so there is nothing for it to enable.

## No feature auto-discovery

Mesa's Meson build looks up the dependency of every `auto` feature option and enables the feature when the dependency is found. In a vcpkg build that lookup sees the whole installed tree (*`pkg-config` and `cmake_prefix_path` both point there*), so without precautions the result depends on whatever other ports happen to be installed alongside, and the vcpkg ABI hash of this port knows nothing about it - a binary-cached package built in one project can then carry a dependency that another project restoring it does not have. That is why the `portfile.cmake` passes `-Dauto_features=disabled`: every `auto` feature becomes `disabled`, and only the options that the `portfile.cmake` sets explicitly are enabled.

The problem that brought this up was SPIRV-Tools, which gets into a consumer's installed tree via `glslang`, `tint` or `dawn`. When Mesa found it, `libvtn` (*the SPIR-V to NIR frontend that `spirv_to_dxil` links*) was compiled with `HAVE_SPIRV_TOOLS`, and `spirv_to_dxil` ended up referencing `spv*` symbols, which consumers then had to resolve by linking SPIRV-Tools themselves. SPIRV-Tools is redundant for `spirv_to_dxil`: its only use is `spirv_print_asm()` in `src/compiler/spirv/vtn_debug.c`, which disassembles the input shader when `MESA_SPIRV_DEBUG=asm` is set (*without SPIRV-Tools it prints a "Cannot dump SPIR-V assembly" message instead*), and nothing in `src/microsoft/` uses it. It is disabled explicitly with `-Dspirv-tools=disabled` too, so that it stays disabled even if `auto_features` is ever dropped.

What `spirv_to_dxil` links, as of `26.3.1`:

- `src/microsoft/spirv_to_dxil/meson.build` - `idep_nir`, `idep_vtn`, `idep_libdxil_compiler`
- `src/microsoft/compiler/meson.build` - `idep_nir_headers`, `dep_valgrind`, `idep_mesautil`, `dep_version`
- `src/compiler/spirv/meson.build` - `dep_spirv_tools`, `idep_nir`, `idep_mesautil`, `dep_valgrind`
- `src/compiler/nir/meson.build` and `src/compiler/meson.build` - `idep_compiler`, `idep_mesautil`, `dep_valgrind` (*and `idep_nir_headers`, which is internal*); see [NIR headers-only builds](#nir-headers-only-builds) for when `libnir` gets compiled at all
- `src/util/meson.build` - `deps_for_libmesa_util`: `dep_zlib`, `dep_zstd`, `dep_valgrind`, `dep_unwind`, `dep_xxhash` (*added by `001-dependencies.patch`, headers only, see [vendored xxHash](#vendored-xxhash)*), plus `dep_libdrm` when found (*never on Windows*), perfetto, gpuvis and sysprof when their boolean options are set (*all `false` by default*), and system libraries (*`dep_clock`, `dep_thread`, `dep_atomic`, `dep_m`, `dep_dl`, `dep_futex`*)

So the only external libraries that can get into `spirv_to_dxil` are:

| Dependency | Mesa option | Default | In this port |
|------------|-------------|---------|--------------|
| SPIRV-Tools | `spirv-tools` | `auto` | disabled, redundant (*see above*) |
| libunwind | `libunwind` | `auto` | disabled by `auto_features`, used only for debug backtraces (*`src/util/u_debug_stack.c`*) |
| valgrind | `valgrind` | `auto` | disabled |
| zlib | `zlib` | `enabled` | the `zlib` feature, disabled by default |
| zstd | `zstd` | `auto` | the `zstd` feature, disabled by default |
| xxHash | - | - | always, from the `xxhash` port instead of Mesa's copy, headers only (*nothing to link*) |

Neither zlib nor zstd is needed for `spirv_to_dxil` on Windows. Both are used for compression in `src/util/compress.c`, which is wrapped entirely in `HAVE_COMPRESSION`, and the only user of that is the shader cache, which Mesa always disables on Windows (*`get_option('shader-cache').require(host_machine.system() != 'windows')`*). The other zlib uses are `util_hash_crc32()` in `src/util/crc32.c`, which falls back to its own table without `HAVE_ZLIB`, and, since `26.3`, the gzip-compressed trace output of `src/util/perf/u_trace.c` (*`U_TRACE_HAS_COMPRESS` is `HAVE_ZLIB`*), which is GPU tracing for drivers and is never used by `spirv_to_dxil`. zlib was a mandatory dependency of the port in the first commit of `26.1.1` (*`dea31ab`*), and `0f133cc` made it the optional `zlib` feature, replacing that version's `git-tree` in place. The zlib and zstd hunks of `001-dependencies.patch` only matter with the `zlib` and `zstd` features enabled, and they cover every `zlib.h` and `zstd.h` include in the source tree, built here or not, so that enabling another component later doesn't fail on a missed one (*`rg -n '#\s*include\s*[<"](zlib|zstd)\.h' src include` on the patched tree finds nothing*).

zlib and zstd are looked up with `method : 'cmake'` (*`001-dependencies.patch`*), which relies on two patches of `vcpkg-tool-meson`: `006-cmake-find-package-config.patch` makes that a `find_package(... CONFIG)`, and `007-zlib-cmake-package-name.patch` makes Meson ask for the CMake package `zlib` instead of `ZLIB`. Without `007` it ran `find_package(ZLIB CONFIG)`, which on a case-sensitive filesystem doesn't match this registry's `zlibConfig.cmake`, so the `zlib` feature failed on Linux with `Dependency ZLIB not found` and worked only on Windows (*and macOS*). zstd was never affected, because the patch looks it up as `zstd`, which matches `zstdConfig.cmake`. Meson's target guess is case-insensitive, so it picks `zlib::zlib` and `zstd::zstd` either way.

Other dependencies that Mesa looks up (*expat, libva, lua, libelf, libudev, DirectX-Headers and so on*) can still show up as found in the configuration log, either because they are looked up with `required : false` regardless of any option, or because they belong to other components - but they are not linked into `spirv_to_dxil`.

## Vendored xxHash

Mesa vendors xxHash as a single header, `src/util/xxhash.h` (*`0.8.3` as of `26.3.1`, per `XXH_VERSION_*` in the header*), and on 2026-12-02 that copy was byte-for-byte identical to upstream `v0.8.3`. As it is unmodified, the port uses the `xxhash` port instead (*`0.8.4`, `"version>=": "0.8.4"` in `vcpkg.json`*): `portfile.cmake` deletes the copy right after the sources are fetched, so a missed include fails the build instead of quietly using it, and `001-dependencies.patch`:

- looks the port up with `dependency('xxHash', method : 'cmake')` in the top-level `meson.build`. Meson has no built-in `xxhash` dependency, so it asks CMake for exactly `xxHash`, which matches the port's `xxHashConfig.cmake` on any filesystem (*unlike zlib, see above*);
- adds it to `deps_for_libmesa_util` as `partial_dependency(compile_args : true, includes : true)`, so it reaches everything that uses `idep_mesautil` without anything to link;
- removes `xxhash.h` from the file list in `src/util/meson.build`;
- changes every include of the copy (*`"util/xxhash.h"`, `<util/xxhash.h>` and one `"xxhash.h"` in `src/util/hash_table.c`, 29 files as of `26.3.1`*) to `<xxHash/xxhash.h>`, built here or not. The directory is `xxHash` with that capitalization, because the `xxhash` port installs its headers under its CMake project name, and on a case-sensitive filesystem `<xxhash/xxhash.h>` is not found.

Every file built here that includes it defines `XXH_INLINE_ALL` (*as of `26.3.1` only `src/intel/tools/intel_monitor_eustall.c` and the test `src/mesa/main/tests/disable_windows_include.c` don't, and neither is built*), so the hash functions are compiled into each user as static functions, and `spirv_to_dxil` (*through `util/hash_table.c`, `util/u_printf.c` and six NIR passes*) has nothing to resolve from the `xxhash` library. That is why consumers don't need to link xxHash and `FindSpirvToDxil.cmake` doesn't mention it. With `XXH_INLINE_ALL` the header also ignores the `XXH_IMPORT` that the `xxhash` port's target passes on when it is a DLL. What `spirv_to_dxil` compiles calls only `XXH32()` and `XXH64()`; drivers that aren't built here also use the `XXH64` streaming functions, `XXH3_64bits()`, `XXH3_64bits_withSeed()` and the internal `XXH_rotl32()` macro, all still there in `0.8.4`. The results of all of these are fixed across `0.8.x`, so the version step changes no hash values. The `-DXXH_FORCE_ALIGN_CHECK=0 -DXXH_FORCE_MEMORY_ACCESS=0` that `idep_mesautil` passes (*a workaround for GCC miscompiling unaligned reads under strict aliasing, fixed in xxHash `0.8.4` itself*) still applies to the port's header. The copy was the only BSD-2-Clause code in Mesa, so `BSD-2-Clause` and `src/util/xxhash.h` are no longer in this port's `license` and copyright file: they come with the `xxhash` port.

## Build tools

The Flex and Bison tools are acquired only with the `opengl`, `gles1` or `gles2` features. Mesa requires them when `needs_flex_bison` in its `meson.build` is true, which is `with_any_opengl or with_freedreno_vk or with_intel_tools or with_gallium` as of `26.3.1` - they generate the GLSL compiler, glcpp and `src/mesa/program` parsers, the Intel and Freedreno assemblers. This port has no Gallium or Vulkan drivers and does not pass `-Dtools`, so `with_any_opengl` (*`opengl`, `gles1` or `gles2`*) is the only part of it that applies here. Should the port ever enable Gallium drivers (*`-Dgallium-drivers`*) or Mesa tools (*`-Dtools`*), the condition in `portfile.cmake` has to be extended.

## NIR headers-only builds

Since `26.2` (*`931dba21`, "nir: Only build NIR headers when with_gfx_compute is false", MR !41493*) `src/compiler/nir/meson.build` has `with_nir_headers_only = not with_gfx_compute or (...)`, and `with_gfx_compute` (*top-level `meson.build`*) is true only with OpenGL, Vulkan, CLC or video encoding. This port enables none of them, so without a patch `libnir` gets compiled from `nir_stub.c` alone, and `spirv_to_dxil` references NIR functions that nothing defines: the `spirv2dxil` executable and the shared library fail to link, and the static library would just carry the undefined symbols on to consumers. `005-full-nir-for-spirv-to-dxil.patch` is the one-line fix from MR [!42577](https://gitlab.freedesktop.org/mesa/mesa/-/merge_requests/42577) (*`(not with_gfx_compute and not with_spirv_to_dxil) or (`*), which was still open on 2026-12-02, with upstream `main` and the `26.3` branch both unpatched.

`with_gfx_compute` also controls `HAVE_GFX_COMPUTE`, but as of `26.3.1` the only header that reads it (*`src/util/u_stub_gfx_compute.h`*) is included only by radeonsi, so the NIR stub is the only effect it has on `spirv_to_dxil`.

## Pointers passed to bool parameters

MSVC 14.52 (*Visual Studio 2026 18.12*) reports a pointer passed to a `bool` parameter as C4047 (*"'bool' differs in levels of indirection from 'hash_entry *'"*) and C4024 (*"different types for formal and actual parameter"*), even though in C that is a valid implicit conversion, which the MSVC of Visual Studio 18.10 accepted silently. Mesa's `meson.build` passes `/we4024`, so C4024 fails the build. As of `26.3.1` the only such arguments in what `spirv_to_dxil` compiles are the `validate_assert(state, <pointer>)` calls in `src/compiler/nir/nir_validate.c`, which the macro passes into `validate_assert_impl(..., bool cond, ...)`: `004-explicit-pointer-to-bool-conversions.patch` makes the macro pass `!!(cond)` instead. Upstream Mesa (*`main` and `26.3.1` on 2026-12-02*) still has the plain `(cond)`.

Pointers converted to `bool` in an initialization or a `return` (*`nir_print.c`, `nir_propagate_invariant.c`, `nir_split_vars.c`, `util/fossilize_db.c`, `util/mesa_cache_db.c` as of `26.3.1`*) only get C4047, which stays a warning, so they are not patched.

The sites were found on Linux with GCC, by building the `spirv_to_dxil` sources with a fake `stdbool.h` (*`#define bool unsigned char`, C only*) first on the include path, plus `-ftrack-macro-expansion=0`: passing a pointer to a `bool` parameter then becomes a `passing argument N of '...' makes integer from pointer without a cast` diagnostic at the call site. Meson setup takes the `portfile.cmake` options, with `-Dplatforms=[]` instead of `['windows']` and `ninja -k 0`, so every translation unit gets compiled. It reported exactly the eight `nir_validate.c` lines MSVC 14.52 failed on, but it cannot see Windows-only (*`#ifdef _WIN32`*) code. On `26.3.1` (*2026-12-02*) the same sweep found the eight `validate_assert` calls again without the patch (*`nir_validate.c` lines 333, 381, 1128, 1138, 1151, 1551, 1579 and 2009*), none with it, and the initializations and `return`s still only in the five files above. Meson makes GCC colour its diagnostics (*`-fdiagnostics-color=always`*), so the escape codes split `passing argument 2 of 'validate_assert_impl'` apart, and only the uncoloured tail `makes integer from pointer without a cast` is safe to search the log for.

Microsoft's port takes the broad route instead: its `001-warnings-not-errors.patch` turns `/we4020`, `/we4024` and `/we4189` into level-3 warnings (*`/w34020` and so on*). That would make both `003-disable-we4189.patch` and `004-explicit-pointer-to-bool-conversions.patch` unnecessary, but it would also hide every future wrong-type or wrong-count argument, so this port keeps fixing the actual sites.

## Updating to a new version

Check that the above still holds:

1. Look through the `dependencies :` of the files listed above, and `deps_for_libmesa_util` in particular, for new external dependencies;
2. Compare `meson.options` with the previous version for new `auto` features: they are disabled now, so a new one that `spirv_to_dxil` actually needs has to be enabled explicitly in the `portfile.cmake`;
3. Check that `needs_flex_bison` in `meson.build` still matches the condition for acquiring flex and bison in the `portfile.cmake`, see [build tools](#build-tools);
4. After building, check `buildtrees/mesa/config-<triplet>-rel-out.log` (*and `-dbg-`*) for `Run-time dependency ... found: YES` lines, and the installed `spirv_to_dxil.lib` for undefined symbols of libraries that the port does not depend on (*for example, with `dumpbin /symbols`*);
5. Check whether `004-explicit-pointer-to-bool-conversions.patch` is still needed (*upstream may have made the conversion explicit, or MSVC may have stopped reporting it*) and whether new pointer-to-`bool` arguments appeared, see [pointers passed to bool parameters](#pointers-passed-to-bool-parameters);
6. Check `with_nir_headers_only` in `src/compiler/nir/meson.build`, and drop `005-full-nir-for-spirv-to-dxil.patch` once MR !42577 (*or another fix*) is in, see [NIR headers-only builds](#nir-headers-only-builds);
7. Look for new `zlib.h` and `zstd.h` includes (*`rg -n '#\s*include\s*[<"](zlib|zstd)\.h' src include`*) and add them to `001-dependencies.patch`;
8. Compare `meson_version` in the `project()` of the top-level `meson.build` with the version of `vcpkg-tool-meson` (*`>= 1.5.0` as of `26.3.1`*);
9. Check that the vendored xxHash is still unmodified, with the version taken from `XXH_VERSION_*` in `src/util/xxhash.h` of the unpatched sources: `diff <(curl -sS https://raw.githubusercontent.com/Cyan4973/xxHash/v<version>/xxhash.h) src/util/xxhash.h` must print nothing, otherwise the copy has to stay vendored. Then look for new includes of it (*`rg -n '#\s*include\s*[<"](util/)?xxhash\.h[>"]' src include --glob '!src/util/xxhash.h'`*) and add them to `001-dependencies.patch`, and check that every file built here that includes it defines `XXH_INLINE_ALL`: one that doesn't would need the `xxhash` library linked, and consumers of the static library would then have to link it too.
