# Maintainer notes

## Name and the conflict with xz

This port is the LZMA SDK by Igor Pavlov, who created the LZMA algorithm for 7-Zip, so it keeps the name `lzma` (*package `lzma`, target `7z::lzma`, binaries `lzma`*). The `xz` port (*XZ Utils*) names its library `lzma` too, as upstream xz does (*`liblzma` on every Linux distribution*), so the two ports install the same files: `lib/liblzma.a`/`liblzma.so` and `debug/lib/liblzmad.a`/`liblzmad.so`, and `lzma.lib`/`lzmad.lib` (*and `lzma.dll` for a shared xz*) on Windows. The headers do not clash (*`include/lzma/` here, `include/xz/` there*).

So the two exclude each other, the way `openssl` and `boringssl` do: each portfile stops with a `FATAL_ERROR` when the other one's `share/<port>/copyright` is installed. Keep the two checks in sync. vcpkg would refuse the second port anyway because of the conflicting files, but only after building it.

For comparison, Fedora packages the same SDK as `lzma-sdk`, with `liblzmasdk.so` and the headers in `/usr/include/lzma-sdk/`, because `/usr/include/lzma` belongs to `xz-devel`.

## Sources

The sources come from the 7-Zip repository `ip7z/7zip`, which has a tag for every release. The SDK archive itself (*`lzma<NNNN>.7z`*) is published as an asset of the GitHub release with the same tag, and 7-zip.org links to it (*`https://7-zip.org/a/lzma2606.7z` does not exist*). Before 26.06 the port downloaded the archive, with a copy on files.decovar.dev as a fallback, which is no longer used.

The repository has more in `C/` than the SDK archive (*26.06: `Blake2s`, `BwtSort`, `HuffEnc`, `Md5`, `Ppmd7aDec`, `Ppmd8*`, `Sha1*`, `Sha3`, `Sha512*`, `Xxh64` and `ZstdDec`*), so `CMakeLists.txt` lists the sources and headers one by one rather than with a wildcard. On every update:

- download the SDK archive from the release and check that every file in its `C/` and `Asm/` is the same in the repository at the new `REF` (*`diff -r --strip-trailing-cr`, as the archive has CRLF; for 26.06 all 143 files matched*)
- compare the archive's `C/*.c` and `C/*.h` against the two lists (*the file list did not change between 26.01 and 26.06*)
- check that no installed header includes one of the internal ones (*see below*)

## Library

The library is the whole C part of the SDK: every `C/*.c` except `DllSecur.c`, which hardens DLL loading for 7-Zip's own executables. That is LZMA (*with the simple `LzmaLib.h` interface*), LZMA2, XZ, the 7z archive decoder, the BCJ/BCJ2/Delta filters, PPMd var.H, CRC32, CRC64, SHA-256 and AES. Upstream's own builds of the C part are only programs and a DLL: `C/Util/LzmaLib` (*the `LzmaLib.h` sources only*), `C/Util/7z` (*7z extraction*), `C/Util/Lzma` (*the `lzma` tool*) and `C/Util/SfxSetup` (*the installer SFX*). Up to 26.01 this port built only the `LzmaLib` set and installed only `LzmaLib.h` and `7zTypes.h`.

The installed headers are all `C/*.h` except the internal `Compiler.h`, `DllSecur.h`, `LzFind.h`, `LzFindMt.h`, `LzHash.h`, `MtCoder.h`, `MtDec.h`, `Precomp.h`, `RotateDefs.h` and `Threads.h`. `Compiler.h` in particular must not reach consumers: it disables compiler warnings with pragmas. They go flat into `include/lzma/`, as they include each other with quotes, so consumers include `<lzma/LzmaLib.h>`, `<lzma/7z.h>` and so on.

Definitions that upstream's makefiles use:

- `Z7_PPMD_SUPPORT` for `7zDec.c`, as upstream's 7zdec has it (*`C/Util/7z/makefile.gcc`*), so the 7z decoder supports PPMd. No header depends on it
- `_REENTRANT`, `_FILE_OFFSET_BITS=64` and `_LARGEFILE_SOURCE` everywhere but Windows, as `C/7zip_gcc_c.mak` has them; that gives `7zFile.c` 64-bit file offsets on 32-bit platforms. They are private, as no public header uses `off_t`

The optional assembler sources (*`Asm/`, for example `LzmaDecOpt.asm` with `Z7_LZMA_DEC_OPT`*) are not used. Microsoft's `7zip` port shows how to add them.

Windows is static only. The sources have no symbol export annotations, and upstream's DLL exports just `LzmaCompress()` and `LzmaUncompress()` (*`C/Util/LzmaLib/LzmaLib.def`*), so a DLL would hide the rest of the installed API.

No third-party code is vendored. PPMd and SHA-256 are Igor Pavlov's own code, based on public domain code by Dmitry Shkarin and Wei Dai, which is what the copyright text mentions.

## Multithreading

LZMA (*the match finder, and `LzmaCompress()` uses 2 threads by default*), the LZMA2 encoder and decoder and the XZ encoder and decoder use threads. On every platform but Windows the exported target links `Threads::Threads` (*as `$<LINK_ONLY:Threads::Threads>` for the static library*), and the installed config calls `find_dependency(Threads REQUIRED)` through `PROJECT_DEPENDENCIES_FOR_PACKAGE`. Up to 26.01 the port did not link threads at all.

Emscripten without `-pthread` (*the `decovar-wasm32-emscripten` triplet*) has the pthread functions, but `pthread_create()` always fails there. With 26.01, `LzmaCompress()` with its default parameters failed there (*it returned `-2013265782` instead of `SZ_OK`*). So `CMakeLists.txt` builds the library single-threaded when `__EMSCRIPTEN_PTHREADS__` is not defined, with upstream's `Z7_ST`. That definition is public, because two structs of the public headers lose members with it: `CLzma2DecMtProps` (*`Lzma2DecMt.h`*) and `CXzDecMtProps` (*`Xz.h`*). `decovar-wasm32-emscripten-pthreads` gets threads. All sources compile with `Z7_ST`, and `MtCoder.c` and `MtDec.c` are empty then.

## AVX2

Up to 26.01 the port had a default feature `enable-avx2`, which added `/arch:AVX2` to `CMAKE_C_FLAGS` on Windows. It came from 22.01 (*2023*), where clang-cl could not compile the AVX2 code in `LzFind.c` without it. `LzFind.c` now compiles its one AVX2 function (*`LzFind_SaturSub_256`*) with `__attribute__((__target__("avx2")))` and includes `<avxintrin.h>`/`<avx2intrin.h>` for clang-cl itself, and it calls that function only when `CPU_IsSupported_AVX2()` says so. The global flag, on the other hand, let the compiler use AVX2 anywhere. With clang-cl and `/arch:AVX2`, `MatchFinder_Construct()` and `LzFind_SaturSub_32()` had AVX instructions too, and those run on every CPU, so the library would crash on CPUs without AVX2. Both the feature and the flag are gone since 26.06.

That was checked on 2026-12-09 with emsdk's clang in clang-cl mode (*`--target=x86_64-pc-windows-msvc`*) and stub CRT headers. Without `/arch:AVX2`, `LzFind.c`, `LzFindOpt.c`, `AesOpt.c`, `Sha256Opt.c`, `7zCrcOpt.c`, `XzCrc64Opt.c` and `SwapBytes.c` compiled without errors or warnings, and only `LzFind_SaturSub_256()` had `ymm` instructions. The sources that include `<windows.h>` could not be compiled in the container, so a real ClangCL build still has to be done on Windows.

## Upstream issues

`XzUnpacker_CodeFull()` (*and the direct output buffer mode of `XzUnpacker_SetOutBuf()` in general*) decodes only single-block XZ streams correctly. For a stream with several blocks (*what `Xz_Encode()` writes with a `blockSize` or with several threads*) it fails with `SZ_ERROR_CRC` or returns wrong data. The reason is in `XzDec.c` (*`XzDecMix_Init(&p->decoder, &p->block, p->outBuf, p->outBufSize)` in `XzUnpacker_Code()`*): every block is decoded to the start of the output buffer, not to `p->outBuf + p->outDataWritten`. 7-Zip itself uses that mode only for one block at a time (*`DecodeBlock()` in `CPP/7zip/Archive/XzHandler.cpp`, and `SquashfsHandler.cpp`*), so it does not run into this. The partial output buffers of `XzUnpacker_Code()` are not affected (*tested with the same multi-block streams*). The multithreaded `XzDecMt_Decode()` was not tested. The same happens with 26.01 and 26.06 built with plain gcc outside the port, so this is upstream's, and it is not reported to upstream as of 2026-12-09.
