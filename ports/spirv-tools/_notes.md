# Maintainer notes

<!-- MarkdownTOC -->

- [Version and the SPIRV-Headers pairing](#version-and-the-spirv-headers-pairing)
- [Installed CMake packages](#installed-cmake-packages)
- [Installed headers](#installed-headers)
- [Quoted includes of SPIRV-Headers](#quoted-includes-of-spirv-headers)

<!-- /MarkdownTOC -->

## Version and the SPIRV-Headers pairing

The `REF` is the commit of a `vulkan-sdk-*` tag (*which SPIRV-Tools usually also tags as `vYYYY.N`*), and the version is that commit's committer date in UTC: `2026.9.10` is `ef96ed763b43b59b33b31b362f09a02b729fa1c9` (*`vulkan-sdk-1.4.363.0` and `v2026.4`, committed on 2026-09-10 13:28 UTC*). `spirv-headers`, `vulkan-headers` and `vulkan-utility-libraries` follow the same scheme.

Update `spirv-headers` to the same SDK tag together with this port, and keep the `version>=` on it in `vcpkg.json` at that version: SPIRV-Tools generates its tables from the grammar files of the installed SPIRV-Headers and includes its headers, and a new SPIRV-Tools needs the new ones. At `vulkan-sdk-1.4.363.0` those were `extinst.nonsemantic.graph.debuginfo.grammar.json`, `extinst.arm.experimental-ml-operations.grammar.json` and `extinst.nonsemantic.debugprintf.grammar.json` (*read in `source/CMakeLists.txt`*) and the matching headers (*included in `source/val/validate_extensions.cpp`*).

## Installed CMake packages

Upstream installs one CMake package per library, each into `lib/cmake/<package>/`: `SPIRV-Tools`, `SPIRV-Tools-diff`, `SPIRV-Tools-link`, `SPIRV-Tools-lint`, `SPIRV-Tools-opt` and `SPIRV-Tools-reduce` (*and `SPIRV-Tools-fuzz` with `SPIRV_BUILD_FUZZER`, which the port does not enable*). The portfile fixes up each of them, all but the last with `DO_NOT_DELETE_PARENT_CONFIG_PATH`, because the last `vcpkg_cmake_config_fixup()` recursively deletes `lib/cmake`, together with any package that was not fixed up by then. Until 2026.9.10 that silently dropped the `SPIRV-Tools-diff` package, while its library was installed. On a version update, check `source/*/CMakeLists.txt` for packages installed with `install(EXPORT …)` that the portfile does not fix up yet.

All the packages but `SPIRV-Tools` get their config from `spvtools_generate_config_file()` in the top-level `CMakeLists.txt`, which includes `<package>Targets.cmake`, but upstream exports `SPIRV-Tools-reduce` (*and `SPIRV-Tools-fuzz`*) as `<package>Target.cmake`, so `find_package(SPIRV-Tools-reduce)` failed with `include could not find requested file` (*still so at `vulkan-sdk-1.4.363.0`*). Since 2026.9.10 the patch exports both as `…Targets.cmake`. On a version update, check that every `install(EXPORT … FILE …)` name matches what the config includes (*`SPIRV-Tools` has a config of its own, which includes `SPIRV-ToolsTarget.cmake`, as exported*), for example with a project that calls `find_package()` for every package in `usage`.

The patch also replaces upstream's `SPIRV-Tools-static`/`SPIRV-Tools-shared` pair with a single `SPIRV-Tools` target, which is what `usage` describes, and the port is static-only (*see the comment at `vcpkg_check_linkage()`*), so the patch fails if `SPIRV_TOOLS_BUILD_STATIC` and `BUILD_SHARED_LIBS` disagree.

## Installed headers

Upstream installs `libspirv.h`, `libspirv.hpp`, `optimizer.hpp` and `linker.hpp`, but not `linter.hpp`, although it installs the `SPIRV-Tools-lint` library, so since 2026.9.10 the patch installs that one too. `SPIRV-Tools-reduce` and `SPIRV-Tools-diff` have no public headers at all (*upstream uses them in its command-line tools*).

With the `with-source-headers` feature the patch installs `source/*.h`, `source/opt/*.h` and `source/util/*.h` into `include/spirv-tools/source/`, and the portfile rewrites their `#include "source/…"` to `#include "spirv-tools/source/…"`. Two of them include files generated in the build directory, `core_tables_header.inc` (*`source/table2.h`*) and `OpenCLDebugInfo100.h` (*`source/opt/instruction.h`*), which the patch installs and the portfile rewrites the includes of. On a version update, check that the installable headers include no other generated files; at 2026.9.10 they did not, and `NonSemanticShaderDebugInfo100.h` was included by none of them. The precompiled header sources (*`source/pch_source.h` and `source/opt/pch_source_opt.h`*) are excluded since 2026.9.10: they are only for building SPIRV-Tools, and `pch_source.h` includes `source/val/` headers, which are not installed, so it could not be included.

## Quoted includes of SPIRV-Headers

The patch changes `#include "spirv/…"` to `#include <spirv/…>` in the files it lists, but upstream has more of them (*`source/opt/instruction.h`, `source/val/validate_layout.cpp` and `source/val/validate_pipe.cpp` at 2026.9.10*), which keep the quoted form and compile just as well, as SPIRV-Headers is found through the include path either way. So that conversion is not needed for building, and a version update does not have to extend it to other files; in 2026.9.10 only the new includes in the hunks of `source/val/validate_extensions.cpp` were converted, for consistency within that file.
