# Maintainer notes

<!-- MarkdownTOC -->

- [Version](#version)
- [SPIRV-Headers instead of the vendored copies](#spirv-headers-instead-of-the-vendored-copies)
- [Patch](#patch)
- [Options](#options)

<!-- /MarkdownTOC -->

## Version

The `REF` is the commit of a `vulkan-sdk-*` tag, and the version is that commit's committer date in UTC, the same scheme as in `spirv-tools` and `spirv-headers`: `2026.9.16` is `f11ba9f0b21ba8fc15153d50a2a1ae31ab1cf8f7` (*`vulkan-sdk-1.4.363.0`, committed on 2026-09-16 11:27 UTC*). Update it to the same SDK tag as those two ports, and keep the `version>=` on `spirv-headers` in `vcpkg.json` at the version of that tag.

Upstream's own library version is the C API ABI version in the top-level `CMakeLists.txt` (*`spirv-cross-abi-major`/`-minor`/`-patch`, `0.68.0` at `vulkan-sdk-1.4.363.0`*), which `spvc_get_version()` returns; it is not used for the port version.

## SPIRV-Headers instead of the vendored copies

SPIRV-Cross carries its own copies of `spirv.h`, `spirv.hpp`, `GLSL.std.450.h` and `NonSemanticShaderDebugInfo100.h` from SPIRV-Headers in its root folder, and upstream installs the first three as public headers. The portfile deletes all four, and the patch includes them from the `spirv-headers` port instead (*`<spirv/unified1/…>`*), removes them from the CMake source lists and links `SPIRV-Headers::SPIRV-Headers` `PUBLIC` to every library, as the public headers include them (*`spirv_common.hpp` and `spirv_cross.hpp` include `spirv.hpp`, `spirv_glsl.hpp` includes `GLSL.std.450.h`, `spirv_cross_c.h` includes `spirv.h`*). Every library needs that link itself, because upstream links the SPIRV-Cross libraries to each other `PRIVATE`, so a consumer of `spirv-cross-glsl` gets no include directories through `spirv-cross-core`.

The copies were not modified: at `vulkan-sdk-1.4.363.0` `spirv.h` and `spirv.hpp` were byte-identical to SPIRV-Headers `ad9184e76a66b1001c29db9b0a3e87f646c64de0` (*`vulkan-sdk-1.4.350.0`, the `SPIRV_HEADERS_REV` in upstream's `checkout_glslang_spirv_tools.sh`*), and the other two differed from it only in their license comment. So SPIRV-Cross 2026.9.16 builds against the newer SPIRV-Headers of `vulkan-sdk-1.4.363.0` here; on x64-linux it compiled, and a test shader produced GLSL, MSL and HLSL of the same sizes as with the vendored copies (*only the sizes were compared*).

On a version update:

- look for further SPIRV-Headers files in the root folder (*upstream's `.reuse/dep5` lists them under `LicenseRef-KhronosFreeUse`*), add them to the `file(REMOVE …)` in the portfile and convert their includes
- `rg '#include "(spirv\.hpp|spirv\.h|GLSL\.std\.450\.h|NonSemanticShaderDebugInfo100\.h)"'` over the sources for new quoted includes of them (*the patch converts 9 at `vulkan-sdk-1.4.363.0`, in `spirv_common.hpp`, `spirv_cross.hpp`, `spirv_cross_c.h`, `spirv_glsl.hpp`, `spirv_cross.cpp`, `spirv_glsl.cpp`, `spirv_hlsl.cpp`, `spirv_msl.cpp` and `spirv_parser.cpp`*); a missed one fails the build, as the file is gone
- compare the copies with the SPIRV-Headers commit from `SPIRV_HEADERS_REV` in `checkout_glslang_spirv_tools.sh`. If SPIRV-Cross ever modifies them, they have to stay vendored

```sh
for f in spirv.h spirv.hpp GLSL.std.450.h NonSemanticShaderDebugInfo100.h; do
    diff <spirv-headers>/include/spirv/unified1/$f <spirv-cross>/$f > /dev/null && echo "$f identical" || echo "$f differs"
done
```

`main.cpp` (*the CLI, which the port does not build*) and `tests-other/` do not include these headers directly.

## Patch

`001-dependencies-and-installation.patch` changes the top-level `CMakeLists.txt` and the includes described above, and has to keep these properties when it is rebased:

- `SPIRV-Headers` found with `find_package(SPIRV-Headers CONFIG REQUIRED)`, linked as described above
- the include directory of the targets is `include`, not upstream's `include/spirv_cross`, so consumers include `<spirv_cross/spirv_glsl.hpp>`; the headers are still installed into `include/spirv_cross/` and include each other with quotes, so they find each other next to themselves. The unprefixed `<spirv_glsl.hpp>` no longer works
- the `d` debug postfix on every platform, as the registry's usual `CMAKE_DEBUG_POSTFIX` cache variable (*upstream sets it only on `WIN32`*)
- no pkg-config files: upstream installs `spirv-cross-c.pc` with `SPIRV_CROSS_STATIC` and `spirv-cross-c-shared.pc` with `SPIRV_CROSS_SHARED`, and both blocks are removed. The static one was wrong anyway: it has only `-lspirv-cross-c`, without the back-end libraries that the static C API needs, and without the debug postfix
- package configs that find their dependencies. Upstream installs one CMake package per library (*`spirv_cross_<component>` in `share/spirv_cross_<component>/`*), whose `…Config.cmake` is the bare export file, so `find_package(spirv_cross_glsl)` failed with `The following imported targets are referenced, but are missing: spirv-cross-core` unless `spirv_cross_core` was found before it. The patch exports the targets as `…Targets.cmake` instead, and after all the libraries are defined writes a `…Config.cmake` for each that calls `find_dependency(SPIRV-Headers CONFIG)` and `find_dependency()` for the packages of the SPIRV-Cross libraries in its `LINK_LIBRARIES`, and then includes the targets. On a version update, check that the libraries still link each other with `target_link_libraries()` by plain target name, which is what the patch reads

The target names (*`spirv-cross-core`, `spirv-cross-glsl` and so on, not namespaced*) and the package names are upstream's.

Upstream's `spirv-cross-reflect` library does not link `spirv-cross-glsl`, although `CompilerReflection` derives from `CompilerGLSL` (*still so at `vulkan-sdk-1.4.363.0`*), so its package config would not find `spirv_cross_glsl` either. The port does not build it (*`SPIRV_CROSS_ENABLE_REFLECT=0`*); enabling it needs that link added in the patch.

## Options

The port is static-only: upstream's `SPIRV_CROSS_SHARED` builds just the C API as a single `spirv-cross-c-shared` library containing everything, the C++ API has no export macros, and the separate libraries are always `STATIC`.

`SPIRV_CROSS_EXCEPTIONS_TO_ASSERTIONS` is off (*upstream's default, and what Microsoft's port does*), so errors throw `spirv_cross::CompilerError`, and the C API returns them as `spvc_result` with `spvc_context_get_last_error_string()`. Until 2026.9.16 the port had it on. That made `SPIRV_CROSS_THROW` call `abort()` and added `-fno-exceptions` with GCC and Clang, but upstream adds the define `PRIVATE`, so consumers compiled the headers without it: `CompilerError` was declared for them and a `catch` for it compiled, but invalid SPIR-V aborted the process, with exit code 134 and, in Release, no message (*measured with 2026.9.16 on x64-linux before the switch*). Should it ever be turned on again, the define has to reach consumers as well.

`find_package(Git)` is disabled (*`CMAKE_DISABLE_FIND_PACKAGE_Git`*): upstream runs `git describe --always --tags --dirty=+` in its source directory for the revision that the C API reports in `spvc_get_commit_revision_and_timestamp()`. The sources are extracted from an archive and are no Git repository, but the buildtrees folder is often inside one, by default inside the vcpkg clone, and then `git describe` reports the tag of that repository (*verified: a source tree inside a repository tagged `fake-vcpkg-tag` got `Git commit: fake-vcpkg-tag`*). Without Git it is upstream's fallback `unknown`.

The license is `Apache-2.0 OR MIT`, per the SPDX headers of SPIRV-Cross' own sources, and the copyright file has both texts (*`LICENSE`, which is Apache-2.0, and `LICENSES/MIT.txt`*). The vendored SPIR-V headers were under `LicenseRef-KhronosFreeUse`, but they are no longer part of this port.
