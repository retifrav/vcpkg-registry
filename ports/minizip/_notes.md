# Maintainer notes

## Version

minizip is `contrib/minizip/` in zlib's repository, and it has no releases of its own, so the port takes the same commit as the `zlib` port and its version (*`1.4.0` is zlib's `v1.4`, see `ports/zlib/_notes.md`*). Upstream's own `contrib/minizip/CMakeLists.txt` says `1.0.0`, which is not used.

## Build

Upstream's `contrib/minizip/CMakeLists.txt` is not used, the port has its own one:

- one static library, the port is static only (*minizip has no symbol export macros*)
- the target is exported as `zlib::minizip` (*upstream: `MINIZIP::minizip` and `MINIZIP::minizipstatic`*), next to `zlib::zlib` of the `zlib` port, because minizip is a part of zlib (*the same family-namespace pattern as `stb::image-resize`*). The target itself is called `minizip` like the project, with `PROJECT_NAMESPACE_FOR_PACKAGE` set to `zlib`, so consumers do `find_package(minizip CONFIG REQUIRED)` and link to `zlib::minizip`. The CMake package config is in `share/minizip/`, installed by the common `Installing.cmake` and `Config.cmake.in` (*with `find_dependency()` for zlib and, with the `bzip2` feature, for bzip2, which `CMakeLists.txt` lists in `PROJECT_DEPENDENCIES_FOR_PACKAGE`*). The binaries are `minizip` with the `d` debug postfix
- it links `zlib::zlib` as `PUBLIC`, because `ioapi.h`, `unzip.h` and `zip.h` include `zlib.h`
- the public headers are installed into `include/minizip/`, the same set as upstream's library installs (*`crypt.h`, `ints.h`, `ioapi.h`, `mztools.h`, `unzip.h`, `zip.h`, and `iowin32.h` on Windows*). `skipset.h` is private, only `zip.c` uses it (*`crypt.h` refers to its PCG32 generator, but only under `INCLUDECRYPTINGCODE_IFCRYPTALLOWED`, which only `zip.c` defines*)
- upstream's platform checks (*`fopen64`, `fseeko`, `unistd.h`, `off64_t`, the visibility attribute*) are not ported. The one that matters is replaced by the patch, see below

`001-dependencies-headers-paths.patch`:

- changes every `#include "zlib.h"` to `<zlib/zlib.h>` and `#include "bzlib.h"` to `<bzip2/bzlib.h>`, as the `zlib` and `bzip2` ports install them
- makes `ioapi.h` map `fopen64`/`ftello64`/`fseeko64` to `fopen`/`ftello`/`fseeko` on Android below API 24, which has no `fopen64` (*the same condition as `ioapi.h` already uses a few lines above for the large-file defines*). Upstream's own build does it with a `check_symbol_exists(fopen64)` that defines `USE_FILE32API`. assimp used to carry the same fix (*assimp#5408*) in its vendored copy

The `bzip2` feature replaces `#ifdef HAVE_BZIP2` with `#if 1` in the installed headers, because `HAVE_BZIP2` is a `PRIVATE` definition and the headers would otherwise not declare the bzip2 parts to consumers.

Up to `1.2.12` the target was the bare `minizip` and linked a bare `zlib`, which stopped working when the `zlib` port switched to `zlib::zlib` in `1.3.2`: the bare name carried no include directories, so `1.2.12` did not even compile any more. The `-D_ZLIB_H` definition that `1.2.12` had is gone as well. It only made `unzip.h`, `zip.h` and `mztools.h` skip their `#include` of zlib, whose include guard is `ZLIB_H` anyway.

## Dependents

`assimp` uses this port since 6.0.6, instead of its vendored copy of zlib 1.3.1's `contrib/minizip` (*`contrib/unzip/`, without modifications*).

## To check on every update

- whether the file list of upstream's library (*`LIBMINIZIP_SRCS` and `LIBMINIZIP_HDRS` in `contrib/minizip/CMakeLists.txt`*) still matches `sources` and `public_headers`
- whether upstream handles a missing `fopen64` on Android in `ioapi.h` by now, so that the patch can drop that part
