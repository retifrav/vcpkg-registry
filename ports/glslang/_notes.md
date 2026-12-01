# Maintainer notes

<!-- MarkdownTOC -->

- [Version and the SPIRV-Tools pairing](#version-and-the-spirv-tools-pairing)
- [Patch](#patch)
- [Libraries and tools](#libraries-and-tools)
- [SPIRV-Headers instead of the vendored copies](#spirv-headers-instead-of-the-vendored-copies)
- [Options and defines](#options-and-defines)
- [RTTI](#rtti)
- [License](#license)

<!-- /MarkdownTOC -->

## Version and the SPIRV-Tools pairing

The `REF` is the commit of the same `vulkan-sdk-*` tag as in `spirv-tools` and `spirv-headers`, but unlike those ports the version is upstream's own release number, which glslang tags on the same commit: `16.6.0` is `e1b562a8bed273a02f30b59b66a5d499793cede5` (*both `vulkan-sdk-1.4.363.0` and `16.6.0`*). On a version update, check with `git ls-remote --tags` that the two tags point to the same commit.

Upstream supports building against an installed SPIRV-Tools (*`ALLOW_EXTERNAL_SPIRV_TOOLS`, which the `opt` feature enables*) only at the commit in its `known_good.json`. At 16.6.0 that file lists exactly the `REF`s of `spirv-tools` (*`ef96ed763b43b59b33b31b362f09a02b729fa1c9`*) and `spirv-headers` (*`496543121ce6419f23d6fa5d7194ba66c36212d2`*) at `vulkan-sdk-1.4.363.0`. Keep the `version>=` on `spirv-tools` in the `opt` feature at that port's version for the same SDK tag.

## Patch

`001-threads-and-installation.patch` has to keep these properties when it is rebased:

- the CMake package installed into `share/glslang/` instead of `lib/cmake/glslang/`, so the default `vcpkg_cmake_config_fixup()` finds it
- no `Threads` on Apple, neither linked nor found in the installed config (*upstream does both on every `UNIX`*)
- all of `GLSLANG_HEADERS` and `MACHINEINDEPENDENT_HEADERS` installed instead of upstream's short list, so the internal headers (*`Include/intermediate.h`, `MachineIndependent/localintermediate.h`, the HLSL ones and so on*) are available too. Some of them are not self-contained and compile only after other glslang headers, as in upstream's own sources (*7 of the 49 installed at 16.6.0, for example `Include/BaseTypes.h` and `MachineIndependent/iomapper.h`*), but every `#include` in them resolves within the installed tree
- the `d` debug postfix on every platform, as the registry's usual `CMAKE_DEBUG_POSTFIX` cache variable (*upstream sets it only on `WIN32`*); since 16.6.0
- `SPIRV-Tools-opt` looked up in CONFIG mode, by `find_package()` in the top-level `CMakeLists.txt` and by `find_dependency()` in the generated `glslang-config.cmake`; since 16.6.0
- `ENABLE_HLSL` a `PUBLIC` compile definition of the `glslang` target, so consumers get it (*see [Options and defines](#options-and-defines)*); since 16.6.0, and **only until upstream removes the HLSL front end**: once `ENABLE_HLSL` is gone from upstream's `CMakeLists.txt` and headers, drop that hunk from the patch instead of rebasing it
- `ENABLE_OPT=1` a `PUBLIC` compile definition of the `glslang` target with the `opt` feature, so consumers get it (*see [Options and defines](#options-and-defines)*); since 16.6.0. On a version update, check whether upstream exports it by now, and then drop that hunk
- SPIRV-Headers instead of the vendored copies (*see [SPIRV-Headers instead of the vendored copies](#spirv-headers-instead-of-the-vendored-copies)*); since 16.6.0:
    - found with `find_package(SPIRV-Headers CONFIG REQUIRED)` in the top-level `CMakeLists.txt`
    - linked to `glslang` build-only, as `$<BUILD_INTERFACE:SPIRV-Headers::SPIRV-Headers>`, so the installed config has no `find_dependency()` for it
    - the copies removed from `SPIRV_HEADERS`, and `spirv.hpp11` from `PUBLIC_HEADERS`, in `SPIRV/CMakeLists.txt`
    - the includes of the copies changed to `<spirv/unified1/…>`
    - a literal `102` instead of `NonSemanticShaderDebugInfoVersion` in `Builder::makeDebugEntryPoint()`, **only until** the `spirv-headers` port has NSDI 102

## Libraries and tools

Since 15.0.0 everything is compiled into `glslang` (*`CHANGES.md`: "Merge ancillary libraries into main glslang library and stub originals"*), and `SPIRV`, `MachineIndependent`, `GenericCodeGen` and `OSDependent` are built from `stub.cpp` alone and kept for compatibility. `glslang-default-resource-limits` is the only other library with actual code. `usage` says so.

`spirv-remap` was removed in 16.0.0 (*ported to SPIRV-Tools as the `canonicalize-ids` pass*), but the portfile kept copying it until 16.6.0, so with 16.3.0 `glslang[tools]` failed with `Couldn't find tool "spirv-remap"` (*verified with the 16.6.0 sources before the fix; the `StandAlone/CMakeLists.txt` of 16.3.0 builds only `glslang-standalone` as well*). On Unix `glslangValidator` is a symlink to `glslang`, which `vcpkg_copy_tools()` keeps. Only the tools need Python (*`StandAlone/CMakeLists.txt` generates `glsl_intrinsic_header.h` with it*), so the portfile acquires it only for them. On a version update, compare the `add_executable()` calls in `StandAlone/CMakeLists.txt` with `TOOL_NAMES`.

## SPIRV-Headers instead of the vendored copies

glslang carries its own copies of four SPIRV-Headers files in `SPIRV/`: `spirv.hpp11`, `GLSL.std.450.h`, `NonSemanticDebugPrintf.h` and `NonSemanticShaderDebugInfo.h` (*upstream's `REUSE.toml` lists them under `MIT-Khronos-old`, together with glslang's own `GLSL.ext.*.h` and `glslang/MachineIndependent/gl_types.h`*). Since 16.6.0 the portfile deletes them. The patch includes them from the `spirv-headers` port instead (*`<spirv/unified1/…>`*), removes them from `SPIRV_HEADERS` in `SPIRV/CMakeLists.txt`, and links `SPIRV-Headers::SPIRV-Headers` to `glslang` as `$<BUILD_INTERFACE:…>`.

That link uses the plain signature of `target_link_libraries()`, as upstream's other links of `glslang` do, because CMake does not allow mixing the plain and the keyword signatures on one target. It is a build-only dependency on purpose (*user's choice*): none of the installed headers includes these files (*`SpvBuilder.h`, `doc.h`, `spvIR.h` and `spvUtil.h`, which do, are not installed*), so the installed config does not look for SPIRV-Headers. With the `opt` feature, SPIRV-Tools' own config still does.

Upstream installs `spirv.hpp11` itself as `include/glslang/SPIRV/spirv.hpp11`, which the port no longer does. `usage` tells consumers to use `<spirv/unified1/spirv.hpp11>` with `SPIRV-Headers::SPIRV-Headers` instead.

Compared with SPIRV-Headers `496543121ce6419f23d6fa5d7194ba66c36212d2` (*`vulkan-sdk-1.4.363.0`*) with comments stripped, the copies at 16.6.0 were:

- `NonSemanticDebugPrintf.h`: identical
- `GLSL.std.450.h`: only `GLSLstd450Revision` differed (*1 instead of 3*), which only the CLI prints, so `glslang --version` says `GLSL.std.450 Version 100, Revision 3` now
- `spirv.hpp11`: an older copy, missing 11 lines of QCOM enumerators and their `case`s, with nothing of its own
- `NonSemanticShaderDebugInfo.h`: ahead of SPIRV-Headers, with `NonSemanticShaderDebugInfoVersion` 102 instead of 101 (*glslang `4ede04ac`, "Implement DebugEntryPoint instruction in NSDI 102"*)

### NSDI 102

NSDI 102 adds the optional "Current Working Directory" operand to `DebugEntryPoint` (*SPIRV-Headers `71747ddd16`, "Add NSDI 102 new operand", 2026-11-03, after `vulkan-sdk-1.4.363.0`, whose grammar is version 101 with four operands*).

glslang uses the constant only in `Builder::makeDebugEntryPoint()`, and only when it writes that operand. There it passes the constant to `requireNonSemanticShaderDebugInfoVersion()`, which only affects the name of the `OpExtInstImport` (*`NonSemantic.Shader.DebugInfo.<version>`*). The operand is written when `SpvOptions` has a `currentWorkingDirectory` besides the compiler signature and command line, and the `glslang` tool always sets all three with `-gV`.

With the header of the `spirv-headers` port, such modules would say `.101` while carrying the 102 operand, so the patch passes a literal `102` there instead of the constant. SPIRV-Tools at `vulkan-sdk-1.4.363.0` treats every `NonSemantic.Shader.DebugInfo.*` name as the same instruction set (*`source/ext_inst.cpp`*), so its validation and optimization do not depend on the number either way.

### Output check

The SPIR-V output did not change (*16.6.0 on x64-linux*). The `glslang` tools of `glslang[opt,rtti,tools]` with and without the copies were run from the same path and working directory, with the same arguments, as `-gV` writes them into the module. They produced byte-identical SPIR-V and identical messages for:

- GLSL with `-V`, `-g` and `-gV` (*the latter still imports `NonSemantic.Shader.DebugInfo.102`*)
- a compute shader with GLSL.std.450 instructions and float16 constants, with `-gV`, and with `-Os --spirv-val`
- a shader using `debugPrintfEXT`, with and without `-gV --spirv-val`
- HLSL, with and without `-gV --spirv-val`

### On a version update

- drop the literal `102` hunk once `spirv-headers` is at an SDK tag whose `NonSemanticShaderDebugInfo.h` has `NonSemanticShaderDebugInfoVersion` 102 or higher (*the first one after SPIRV-Headers `71747ddd16`*)
- compare upstream's copies with the port's headers again (*below*). If glslang ever needs more than the port's headers have, and a single hunk like the `102` one cannot bridge it, the copy has to stay vendored
- look for further SPIRV-Headers files in `SPIRV/` (*the `MIT-Khronos-old` list in `REUSE.toml`, minus glslang's own `GLSL.ext.*.h`*) and add them to the `file(REMOVE …)` in the portfile
- run `rg '#include "(\.\./SPIRV/)?(spirv\.hpp11|GLSL\.std\.450\.h|NonSemanticDebugPrintf\.h|NonSemanticShaderDebugInfo\.h)"'` over the sources to find new quoted includes of them. At 16.6.0 the patch converts 13 includes in 8 files:
    - `SPIRV/GlslangToSpv.cpp`, `SPIRV/SpvBuilder.h`, `SPIRV/SpvPostProcess.cpp`, `SPIRV/disassemble.cpp`, `SPIRV/doc.h`, `SPIRV/spvIR.h` and `SPIRV/spvUtil.h`
    - `StandAlone/StandAlone.cpp`

    A missed one fails the build, as the file is gone. Several of them are inside `namespace spv { … }` blocks, which stay

```sh
strip() { gcc -fpreprocessed -dD -E -P -x c++ "$1" | sed 's/[[:space:]]\+$//' | grep -v '^\s*$'; }
for f in spirv.hpp11 GLSL.std.450.h NonSemanticDebugPrintf.h NonSemanticShaderDebugInfo.h; do
    echo "== $f"; diff -w <(strip <spirv-headers>/include/spirv/unified1/$f) <(strip <glslang>/SPIRV/$f)
done
```

### `hex_float.h` and `bitutils.h` stay vendored

`SPIRV/hex_float.h` and `SPIRV/bitutils.h` (*`Apache-2.0`*) stay vendored, as glslang has modified them:

- **Origin.** glslang copied them from SPIRV-Tools' `source/util/` in 2016 (*`c9e3c3c9`, together with `GL_AMD_gpu_shader_half_float`; SPIRV-Tools had them in namespace `spvutils` too then, and `hex_float.h` differed from SPIRV-Tools' file of that time only in the license comment and an added `#include <sstream>`*), and adapted them to old MSVC versions (*`033d3ef2` to `021dbb4c` for VS2010, `8268a355` for VS2012*). SPIRV-Tools later moved its own copy into namespace `spvtools::utils`.
- **glslang's own additions.** It later extended `hex_float.h` with the FP8 types (*`05cfcc16`, `GL_EXT_float8_e5m2_e4m3`, and the fix for e4m3 values around infinity in `d09cc266`*) and the FP6 and FP4 ones (*`62f5430e`, `GL_EXT_ocp_microscaling_types`*).
- **Use.** Their only user, `SPIRV/SpvBuilder.cpp`, converts float constants with `HexFloat` and `FloatProxy` of `Float16`, `FloatE5M2`, `FloatE4M3`, `FloatE3M2`, `FloatE2M3` and `FloatE2M1`, rounding with `kRoundToZero`.
- **Why SPIRV-Tools cannot replace them.** SPIRV-Tools at `vulkan-sdk-1.4.363.0` has FP8, FP6 and FP4 types of its own, but with other names and in another namespace (*`spvtools::utils::Float8_E5M2`, `Float8_E4M3`, `Float6_E3M2`, `Float6_E2M3`, `Float4_E2M1`*), and its rounding API differs (*`enum class round_direction { kToZero, … }` instead of glslang's plain `enum round_direction { kRoundToZero, … }`*). Replacing the copies would mean rewriting glslang's constant conversion against that API, and checking that SPIRV-Tools converts these types the same way, which was not done. SPIRV-Tools also installs these headers only with `spirv-tools[with-source-headers]`, which every glslang build would then need, not only `opt`.

On a version update, check whether glslang has started using SPIRV-Tools' own header by then.

## Options and defines

The port keeps upstream's defaults: the HLSL front end on (*`ENABLE_HLSL`, deprecated since 16.6.0 and to be removed in the next major version, upstream issue #4210*), and RTTI and exceptions off (*`-fno-rtti -fno-exceptions` with GCC and Clang, `/GR-` and `_HAS_EXCEPTIONS=0` with MSVC*), except that the `rtti` feature turns RTTI on (*see [RTTI](#rtti)*). Without the `opt` feature, upstream warns `spirv-tools not linked - illegal SPIRV may be generated for HLSL` at configure time.

Upstream adds `ENABLE_HLSL` and `ENABLE_OPT` with `add_compile_definitions()`, so they reach only glslang's own sources and not consumers, although the installed headers test them. No data member depends on either define, so the class layouts are the same either way, but:

- without `ENABLE_HLSL` a consumer does not get `TShader::setHlslIoMapping()`, `setFlattenUniformArrays()` and `setEnvTargetHlslFunctionality1()` (*`Public/ShaderLang.h`*), although the library has them (*verified with 16.6.0: `error: 'class glslang::TShader' has no member named 'setHlslIoMapping'`*), and it compiles other definitions of some inline functions in the internal headers than the library does (*for example, `TIntermediate::getSource()` then always returns `EShSourceGlsl`*). So since 16.6.0 the patch adds `ENABLE_HLSL` to the `glslang` target as a `PUBLIC` compile definition too, which puts it into the `INTERFACE_COMPILE_DEFINITIONS` of the installed `glslang::glslang`. The stubs `glslang::SPIRV` and `glslang::MachineIndependent` link `glslang::glslang`, so they pass it on. This is **only until upstream removes the HLSL front end**; then the hunk goes, as there is nothing left to define. Until 16.6.0 consumers had to define it themselves
- without `ENABLE_OPT=1` a consumer does not get the `SpirvTools*()` functions of `SPIRV/SpvTools.h` (*`SpirvToolsDisassemble()`, `SpirvToolsValidate()`, `SpirvToolsTransform()` and so on*), even with the `opt` feature. So since 16.6.0 the patch adds `ENABLE_OPT=1` to the `glslang` target as a `PUBLIC` compile definition when the optimizer is on, which puts it into the `INTERFACE_COMPILE_DEFINITIONS` of the installed `glslang::glslang` as well. Without the optimizer nothing is exported: upstream's own sources then get `ENABLE_OPT=0`, and the headers test it only with `#if ENABLE_OPT`, never with `#ifdef`, so an undefined `ENABLE_OPT` means the same to them. Unlike `ENABLE_HLSL`, this one is not going away with the HLSL front end; the hunk stays until upstream exports the define itself. Until 16.6.0 consumers had to define it themselves

## RTTI

The `rtti` feature sets upstream's `ENABLE_RTTI`, as the feature of the same name in Microsoft's port does, so glslang is compiled without `-fno-rtti` (*`/GR-` with MSVC*); since 16.6.0. It does not change any define or header, only the compiler flags of glslang's own sources.

Without it, the type info of glslang's classes whose key function (*the first non-inline virtual function*) is in the library does not exist anywhere, so a consumer compiled with RTTI fails to link as soon as it needs one. For example, `dynamic_cast<glslang::TIntermAggregate *>()` on the tree root of a linked program fails with `undefined reference to 'typeinfo for glslang::TIntermAggregate'`, and with `rtti` it links and works, as does `typeid()` on that node (*verified with 16.6.0 on x64-linux, Debug and Release*). Classes whose virtual functions are all inline are not affected, as the consumer emits their type info itself: subclassing `TShader::Includer` and `TIntermTraverser`, including `dynamic_cast` and `typeid` on the consumer's own subclasses, links and works without the feature.

The `spirv-tools` port is always built without RTTI (*`ENABLE_RTTI=0`*). glslang does not derive from any SPIRV-Tools class, so `glslang[opt,rtti,tools]` links fine (*the tools link both*).

## License

The `license` follows upstream's `REUSE.toml` for the files that are compiled or installed:

- `BSD-3-Clause`: most of the sources
- `BSD-2-Clause`: the C interface and the default resource limits
- `Apache-2.0`: `SPIRV/bitutils.h` and `SPIRV/hex_float.h`
- `MIT-Khronos-old`: glslang's own SPIR-V extension headers in `SPIRV/` (*`GLSL.ext.*.h`; the SPIRV-Headers copies there were under it too, but the port deletes them*) and `MachineIndependent/gl_types.h`
- `AML-glslang`: the preprocessor (*`MachineIndependent/preprocessor/`*)
- `GPL-3.0-or-later WITH Bison-exception-2.2`: the parser generated by Bison (*`MachineIndependent/glslang_tab.cpp` and `glslang_tab.cpp.h`*)

Plain `MIT` covers only test files there (*in `Test/` and `gtests/`*). `LICENSE.txt` has all these texts: its "The MIT License" section is the plain MIT, and the `MIT-Khronos-old` terms are at its very end, with the copyright line `2014-2016 The Khronos Group Inc.`. The copyright file adds `LICENSES/MIT-Khronos-old.txt` anyway, which has the same terms with `2014-2020` (*the years of `SPIRV/GLSL.ext.KHR.h`*). Until 16.6.0 the `license` was `Apache-2.0 AND BSD-3-Clause AND MIT AND GPL-3.0-or-later`, without the Bison exception.
