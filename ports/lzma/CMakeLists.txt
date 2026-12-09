cmake_minimum_required(VERSION 3.28)

set(LZMA_VERSION "0.0.0" CACHE STRING "Project version")

project("lzma"
    VERSION "${LZMA_VERSION}"
    LANGUAGES C
)

include(GNUInstallDirs)

set(CMAKE_DEBUG_POSTFIX "d" CACHE STRING "Filename postfix for libraries under DEBUG configuration")

add_library(${PROJECT_NAME})

# the C part of the LZMA SDK, which is every C/*.c file of the SDK archive except DllSecur.c
# (hardening of DLL loading for 7-Zip executables). The 7-Zip repository has more files in C/,
# which are not part of the SDK and are not built
set(sources
    # basics: memory allocation, CPU features detection, threads
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Alloc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/CpuArch.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Threads.c
    # LZMA, including the simple interface of LzmaLib.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/LzFind.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/LzFindMt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/LzFindOpt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/LzmaDec.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/LzmaEnc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/LzmaLib.c
    # LZMA with the x86 filter
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Lzma86Dec.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Lzma86Enc.c
    # LZMA2, with the multithreading for it and for XZ
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Lzma2Dec.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Lzma2DecMt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Lzma2Enc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/MtCoder.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/MtDec.c
    # XZ
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Xz.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/XzDec.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/XzEnc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/XzIn.c
    # 7z archives decoding, streams and files
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zAlloc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zArcIn.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zBuf.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zBuf2.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zDec.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zFile.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zStream.c
    # filters: BCJ, BCJ2 and the other branch converters, Delta
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Bcj2.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Bcj2Enc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Bra.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Bra86.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/BraIA64.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Delta.c
    # PPMd var.H
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Ppmd7.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Ppmd7Dec.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Ppmd7Enc.c
    # checksums and encryption: CRC32, CRC64, SHA-256, AES
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zCrc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zCrcOpt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/XzCrc64.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/XzCrc64Opt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Sha256.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Sha256Opt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Aes.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/AesOpt.c
    # sorting and byte swapping
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Sort.c
    ${CMAKE_CURRENT_SOURCE_DIR}/C/SwapBytes.c
)

# the SDK headers except the internal ones (Compiler.h, DllSecur.h, LzFind.h, LzFindMt.h,
# LzHash.h, MtCoder.h, MtDec.h, Precomp.h, RotateDefs.h, Threads.h), and none of these
# includes those. Compiler.h especially must not get to consumers, as it disables compiler
# warnings with pragmas
set(public_headers
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7z.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zAlloc.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zBuf.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zCrc.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zFile.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zTypes.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zVersion.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/7zWindows.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Aes.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Alloc.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Bcj2.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Bra.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/CpuArch.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Delta.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Lzma2Dec.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Lzma2DecMt.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Lzma2Enc.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Lzma86.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/LzmaDec.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/LzmaEnc.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/LzmaLib.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Ppmd.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Ppmd7.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Sha256.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Sort.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/SwapBytes.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/Xz.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/XzCrc64.h
    ${CMAKE_CURRENT_SOURCE_DIR}/C/XzEnc.h
)

target_sources(${PROJECT_NAME}
    PRIVATE
        ${sources}
)

# the sources and headers include each other with quotes, so building the library
# needs no include directory, and the installed headers find each other the same way
target_include_directories(${PROJECT_NAME}
    PUBLIC
        # where external projects will look for the library's public headers
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# LZMA (with the default 2 threads in LzmaCompress()), LZMA2 and XZ use threads. Emscripten
# has the pthread functions also without `-pthread`, but then no thread can be started,
# and those calls would fail instead of running in the calling thread, so the library
# is built single-threaded there with upstream's `Z7_ST`. That definition has to be public,
# because some structs of the public headers have fewer members with it (CLzma2DecMtProps,
# CXzDecMtProps)
if(EMSCRIPTEN)
    include(CheckSymbolExists)
    check_symbol_exists(__EMSCRIPTEN_PTHREADS__ "" LZMA_EMSCRIPTEN_PTHREADS)
endif()
if(EMSCRIPTEN AND NOT LZMA_EMSCRIPTEN_PTHREADS)
    message(STATUS "Emscripten without -pthread: the library is built single-threaded")
    target_compile_definitions(${PROJECT_NAME}
        PUBLIC
            Z7_ST
    )
elseif(NOT WIN32) # Windows threads need no library
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    target_link_libraries(${PROJECT_NAME}
        PRIVATE
            Threads::Threads
    )
    # the installed config has to find it too
    list(APPEND PROJECT_DEPENDENCIES_FOR_PACKAGE "Threads REQUIRED")
endif()

# as upstream builds the SDK with makefile.gcc (C/7zip_gcc_c.mak), which gives 7zFile.c
# 64-bit file offsets on 32-bit platforms. No public header has an `off_t`, so this
# stays private
if(NOT WIN32)
    target_compile_definitions(${PROJECT_NAME}
        PRIVATE
            _REENTRANT
            _FILE_OFFSET_BITS=64
            _LARGEFILE_SOURCE
    )
endif()

# PPMd method for the 7z decoder, as upstream's 7zdec has it (C/Util/7z/makefile.gcc).
# That is used only inside 7zDec.c, no header depends on it
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/C/7zDec.c
    PROPERTIES
        COMPILE_DEFINITIONS Z7_PPMD_SUPPORT
)

set_target_properties(${PROJECT_NAME} PROPERTIES PUBLIC_HEADER "${public_headers}")

set(PROJECT_NAMESPACE_FOR_PACKAGE "7z")
include("${CMAKE_CURRENT_SOURCE_DIR}/Installing.cmake")
