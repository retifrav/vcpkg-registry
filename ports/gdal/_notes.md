# Maintainer notes

## Vendored dependencies

The way they resolve dependencies is absolutely horrible: fucking self-made functions (*several variants of those*) for finding packages, separation into internal/external discovery (*which does not seem to respect what you tell it to use*), appending `find_dependency()` calls to a bitch-ass long string... Shortly saying, a god-awful abomination.

No one has time to get through all this wretched convolution of not-invented-here crutches in one go, so patching the original CMake project will be progressing gradually.

The third-party code that gets compiled with the drivers and options of this port, as of GDAL `3.13.3`:

| where | what it is | modified by GDAL | port |
|---|---|---|---|
| `frmts/zlib` (*without `contrib/infback9`*), `frmts/gtiff/libtiff`, `frmts/gtiff/libgeotiff`, `frmts/jpeg/libjpeg`, `frmts/png/libpng`, `ogr/ogrsf_frmts/geojson/libjson` | | | `zlib`, `tiff`, `geotiff`, `jpeg-turbo`, `png`, `json-c` |
| `third_party/fast_float` | fast_float 6.1.6 | no (*two Coverity annotations and a typo fix in a comment*) | `fast-float`, since 3.13.3 |
| `third_party/libdivide` | libdivide `8f8dd49` (*2025-05-06, 18 commits after `v5.2.0`*) | no (*one sanitizer annotation*) | `divide`, since 3.13.3 |
| `gcore/sse2neon.h` | sse2neon 1.9.1 | no, byte-identical | `sse2neon`, since 3.13.3 |
| `frmts/zlib/contrib/infback9` | zlib's `contrib/infback9` (*Deflate64 decompression*) | yes | none, stays vendored |
| `apps/argparse` | p-ranav/argparse `8dead89` (*2024-05-09, 39 commits after `v3.0`*) | yes | none, stays vendored |
| `ogr/ogrsf_frmts/shape/shapelib` | Shapelib 1.6.2 | built with GDAL's own settings | none, stays vendored |
| `port/cpl_minizip_*` | minizip (*1.01e for reading, 1.1 for writing*) | yes, rewritten on top of GDAL's virtual file system | stays vendored, the `minizip` port cannot replace it |

The replaced copies are deleted in `portfile.cmake`, so an include that the patch has missed fails the build. The three header-only ones (*`fast-float`, `divide`, `sse2neon`*) are needed only for building GDAL itself: the patch adds their include folders with `include_directories()` and does not link to their targets, so they are neither in the link interface of `GDAL::GDAL` nor in `GDALConfig.cmake`. `sse2neon` is looked for and used only on non-x86 processors (*the `else()` branch of the processor check in `CMakeLists.txt`*), where GDAL enables its ARM NEON optimizations when the header compiles.

What stays vendored and why:

- `infback9` is not zlib's original. Its `README` says it is the copy from `zipfile-deflate64`, which can save and restore its state for incremental decoding, with GDAL's own changes and an added `inflateBack9Copy()`. `infback9.c` differs from the one in zlib 1.4.0 in 195 lines, not counting whitespace. It needs only `zlib.h` from zlib (*it has its own `minified_zutil.h` instead of zlib's internal `zutil.h`*), so it builds against the `zlib` port. Up to 3.13.1 the port deleted it together with the rest of `frmts/zlib` and built GDAL with `ENABLE_DEFLATE64=0`, so `/vsizip/` could not read archives with Deflate64 entries (*the method that the zip tool built into Windows uses for large files*)
- `argparse` has GDAL's own changes on top of that commit (*default values for `store_into()`, the argument name in the "Too few arguments" error, `inf` as a number, usage formatting*): 31 differing lines against `8dead89` and 106 against `v3.2`. It parses the options of the utilities that are part of the library (*`GDALWarpAppOptionsNew()` and the like*), so it is compiled even without the tools. Microsoft's port keeps it vendored too
- Shapelib is forced by upstream: `GDAL_USE_SHAPELIB_INTERNAL` is set to `ON` with `FORCE` whenever the external Shapelib is not used, whatever the portfile passes. Upstream calls the external one "not recommended", because the internal one is compiled with `SAOffset=vsi_l_offset` (*64-bit file offsets on every platform*), `USE_CPL` and renamed symbols
- the smaller pieces that are adapted fragments and not library copies (*MD5, SHA-1 and SHA-256 in `port/`, the algorithms in `alg/` derived from GRASS, GD and libtiff*) stay as they are

Vendored, but not compiled with this port's drivers and options: `third_party/LercLib`, `third_party/libertiff`, `alg/internal_libqhull`, `frmts/gif/giflib`, `frmts/pcraster/libcsf`, `frmts/grib/degrib`, `frmts/hdf4/hdf-eos`, `frmts/mrf/LERCV1`, `frmts/pcidsk/sdk`, `ogr/ogrsf_frmts/cad/libopencad` and `ogr/ogrsf_frmts/flatgeobuf/flatbuffers`. The last one probes for Abseil with `__has_include("absl/strings/string_view.h")`, and this registry has an `abseil` port, so should the FlatGeobuf driver ever be enabled, that probe has to go first (*Microsoft's port replaces it with `(0)`*).

## Dependencies are opt-in

Upstream looks for every library it knows about and by default uses whatever it finds (*`GDAL_USE_EXTERNAL_LIBS`, `ON` by default: "whether detected external libraries should be used by default"*). The port sets `-DGDAL_USE_EXTERNAL_LIBS=0`, so a dependency is used only when the portfile enables it with its own `-DGDAL_USE_<NAME>=1`. `-DGDAL_USE_INTERNAL_LIBS=OFF` does the same for the vendored copies. The libraries that are found are still listed in the configure log (*"has been found, but is disabled due to GDAL_USE_EXTERNAL_LIBS=OFF"*), which is harmless.

Up to 3.13.1 the port had `-DGDAL_USE_EXTERNAL_LIBS=1` and switched the dependencies off one by one. That list was always behind upstream: with 3.13.3 it lacked `ADBCDRIVERMANAGER`, `AVIF`, `EXPRTK`, `GROK`, `JXL_THREADS`, `LIBCSF`, `MUPARSER`, `PCRE` and `PODOFO`. Most of those belong to drivers that are not built here, but muparser and ExprTk are for the expressions of the VRT driver, which is: a GDAL built where one of them was found, on the build host or in the same vcpkg tree, would have compiled that in (*and linked to `muparser::muparser`, which its `GDALConfig.cmake` would then not find*), and nothing in the package ABI reflects that.

Enabling one more dependency takes more than its `-DGDAL_USE_<NAME>=1`:

- its lookup in `cmake/helpers/CheckDependentLibraries*.cmake` has to be replaced with `find_package(<name> CONFIG REQUIRED)` and its own `find_dependency()` line appended to `GDAL_IMPORT_DEPENDENCIES`, as it is done for the ones that are enabled now. The patch comments out the `find_dependency()` lines that upstream's `gdal_check_package()` generates (*they rely on GDAL's own find modules, which are not installed*), so a dependency enabled without that would be missing from `GDALConfig.cmake`, and a static GDAL would not link in a consumer
- the targets and the includes have to be those of this registry's port. For SQLite the lookup and the `sqlite::sqlite3` target are already patched, but the sources of the SQLite-based drivers still include a plain `sqlite3.h`. The same goes for the includes of `libdeflate.h` in `port/cpl_vsil_gzip.cpp` and `lz4.h` in `port/cpl_compressor.cpp`
- the port's `vcpkg.json` gets the dependency

Other things that upstream takes from the build host, and what the port does about them:

- the language bindings. In a shared build upstream builds the C# bindings when it finds SWIG and a .NET SDK or Mono, and the Java ones when it finds SWIG, a JDK, JNI and `ant`. The portfile passes `-DBUILD_CSHARP_BINDINGS=0` and `-DBUILD_JAVA_BINDINGS=0`, next to `-DBUILD_PYTHON_BINDINGS=0`. A static build does not have these two options at all, hence `MAYBE_UNUSED_VARIABLES`
- fast_float: `port/include_fast_float.h` used a system fast_float instead of the vendored one when `__has_include("fast_float/fast_float.h")` found it. The patch removes the probe, as there is only the port's one now
- the Bash completion scripts, which upstream installs for all of its tools, built or not, into a folder that it asks `pkg-config` for (*`bash-completion`*). The portfile passes an empty `-DBASH_COMPLETIONS_DIR=`, which skips them. Up to 3.13.1 the package had 53 of them in `share/bash-completion/completions/`

## No paths of the build host in the library

Upstream compiles the installation prefix into the library in four places: `GDAL_PREFIX` in `cpl_config.h`, `INST_DATA` (*the data files*), `INSTALL_PLUGIN_FULL_DIR` (*the driver plugins*) and `SYSCONFDIR` (*`<prefix>/etc/gdal/gdalrc`*). With vcpkg that prefix is the `packages/gdal_<triplet>` folder on the machine that has built the port. So wherever an application with this GDAL was running, the first GDAL call (*the constructor of the driver manager*) read configuration options from `<that folder>/etc/gdal/gdalrc`, and `GDALAllRegister()` loaded every driver plugin it found in `<that folder>/share/gdal/plugins`, unless `GDAL_DRIVER_PATH` was set. Anyone able to create that path on that machine could have made the application load a library of theirs, either by putting it there as a plugin or through a `gdalrc` that sets `GDAL_DRIVER_PATH`.

The patch removes all four definitions, so nothing of the build host's paths is used at run time:

- the data files (*installed into `share/gdal/data/`*) are found only through `GDAL_DATA`, as a configuration option or an environment variable. An application had to set it before too, since the compiled-in path never existed anywhere but on the build machine
- the configuration is read from the file that `GDAL_CONFIG_FILE` points to, or else from `.gdal/gdalrc` in the user's home folder
- the driver plugins are looked for in `GDAL_DRIVER_PATH`, or else in upstream's fallback for a build without a compiled-in path: `<folder of the executable>\gdalplugins` (*with a backslash, so that is a folder next to the executable only on Windows*), or `/usr/local/lib/gdalplugins` when the path of the executable cannot be found out. The port builds no plugins (*`-DGDAL_ENABLE_PLUGINS=0`*). Upstream's `-DGDAL_AUTOLOAD_PLUGINS=0` would remove the loading altogether, `GDAL_DRIVER_PATH` included, and the port does not set it

Up to 3.13.1 the portfile removed `GDAL_PREFIX` from the installed `cpl_config.h` after the build, which did not change what had been compiled into the library.

What is left in the binaries are the paths of GDAL's own sources in the buildtrees (*from `__FILE__`*), which nothing opens. To check: `strings lib/libgdal.a | rg '/packages/'` has to find nothing.

## Package and binary names

The package, its files and the target have upstream's names: `find_package(GDAL CONFIG REQUIRED)` with `GDALConfig.cmake`, `GDALConfigVersion.cmake` and `GDAL-targets.cmake`, and `GDAL::GDAL`. Upstream installs them into `lib/cmake/gdal/`, and `vcpkg_cmake_config_fixup()` moves them into `share/gdal/`, where CMake finds them for `GDAL` as well, as it matches the folder ignoring case. A consumer written for upstream's installation, for Microsoft's port or for another package manager therefore works unchanged.

The patch makes upstream's `GDAL_DEBUG_POSTFIX` (*`d`*) apply on every platform and not only with MSVC, so the Debug library is `libgdald.a` or `libgdald.so`, like those of the other ports here. Up to 3.13.1 the Debug and the Release libraries had the same name everywhere but with MSVC.

## OpenMP is disabled

GDAL is built without OpenMP: like every other dependency it is not used unless it is enabled (*see above*), and it must not be enabled as it is. By default GDAL looks for OpenMP (*`gdal_check_package(OpenMP ... COMPONENTS "C" CAN_DISABLE)` in `cmake/helpers/CheckDependentLibraries.cmake`*), which causes two problems:

- in a static build the exported `GDAL::GDAL` target gets `OpenMP::OpenMP_C` in its link interface (*the patch links `gcore` to that target*), and `GDALConfig.cmake` gets a plain `find_dependency(OpenMP REQUIRED)`. CMake's `FindOpenMP` only creates targets for the languages that are enabled in the consuming project, so a project with `project(something CXX)` will fail at configure with "*link interface of target "GDAL::GDAL" contains: OpenMP::OpenMP_C but the target was not found*";
    + somewhat related, the same happens to static OpenCV consumers, because `OpenCVConfig.cmake` calls `find_dependency(GDAL)`;
- the resulting package depends on the build host: OpenMP gets found with GCC and MSVC, but usually not with Apple Clang (*which ships no OpenMP runtime*), and nothing in the package ABI reflects that.

Disabling OpenMP should not affect anything important. As of GDAL version `3.13.3`, only these source files are using OpenMP at all:

- `frmts/safe/safedataset.cpp` - the SAFE (*Sentinel-1*) driver, which is an optional driver and so is not built here (*`-DGDAL_BUILD_OPTIONAL_DRIVERS=0`*);
- `gcore/gdaldataset.cpp` and `gcore/gdal_matrix.hpp` - both of their `#pragma omp parallel for` loops belong to `GDALDataset::ComputeInterBandCovarianceMatrix()`. Nothing inside GDAL calls it (*no driver, not the warper, not even GDAL's own command-line tools*), only applications calling that API directly (*`GDALDatasetComputeInterBandCovarianceMatrix()`, or `GetInterBandCovarianceMatrix()` with `bForce`*). And even then it uses threads only for datasets with 100 or more bands, and only when the application sets `GDAL_NUM_THREADS`, which defaults to `1` there.

The multithreading that applications actually rely on - warping, multithreaded GeoTIFF compression, overviews, VRT, pansharpening, gridding, viewshed - is implemented with GDAL's own thread pool (*`CPLWorkerThreadPool`*), not OpenMP, and so it is not affected. The `#pragma omp simd` loops are not affected either: without OpenMP, GDAL compiles them with `-fopenmp-simd` (*`HAVE_OPENMP_SIMD` in `gdal.cmake`*), which needs no runtime library.

When updating GDAL, re-check that this still holds, as new OpenMP code might appear in what is built here:

``` sh
$ rg -l '#\s*pragma\s+omp|_Pragma\s*\(\s*"omp|\b_OPENMP\b|\bomp_[a-z_]+\s*\(|HAVE_OPENMP' --glob '*.{c,cc,cpp,cxx,h,hpp}' .
```

The two OpenMP hunks in the patch (*linking `gcore` to `OpenMP::OpenMP_C` and the `find_dependency(OpenMP REQUIRED)` line in `gdal.cmake`*) have no effect while OpenMP is disabled. Should it ever be enabled again, the consumer problem has to be solved first, for example by switching GDAL to the `CXX` component throughout: `COMPONENTS "CXX"`, `OpenMP_CXX_FLAGS` and `OpenMP_CXX_INCLUDE_DIRS`, linking to `OpenMP::OpenMP_CXX` and `find_dependency(OpenMP COMPONENTS CXX)` in the config (*a static GDAL is C++, so its consumers link as C++ anyway*).

## Threads

In a static build the exported `GDAL::GDAL` target has `Threads::Threads` in its link interface on every platform except MSVC (*`port/CMakeLists.txt` links `cpl` to it under `NOT MSVC` and `Threads_FOUND`*), so `GDALConfig.cmake` has to call `find_dependency(Threads)` before including `GDAL-targets.cmake`. The line for that is written by `cmake/helpers/CheckDependentLibrariesCommon.cmake`, and the patch has to leave it as it is upstream. It needs no platform check of its own: it is written only under `if(TARGET Threads::Threads)`, and GDAL looks for Threads only in the non-MSVC branch of `cmake/helpers/configure.cmake`, the same platforms where `cpl` links it.

In previous port versions the patch had that line commented out, which went unnoticed, because it kept working by accident: `GDALConfig.cmake` found `tiff`, the config of `tiff` finds `zstd`, and the config of `zstd` `1.5.6` called `find_dependency(Threads)` itself. The `zstd` port stopped doing that with `1.6.0` (*its own target does not need it*), and then a project calling `find_package(GDAL)` failed at configure with "*link interface of target "GDAL::GDAL" contains: Threads::Threads but the target was not found*", unless it had found Threads by itself before that. So every target in the link interface of `GDAL::GDAL` has to be found by `GDALConfig.cmake` itself, also when the config of another dependency happens to find it.

## To check on every update

- the OpenMP search above
- the `strings` check from "No paths of the build host in the library", and whether upstream has added another definition with `CMAKE_INSTALL_PREFIX` or a `CMAKE_INSTALL_FULL_*` in it (*`rg -n 'CMAKE_INSTALL_PREFIX|CMAKE_INSTALL_FULL' --glob 'CMakeLists.txt' --glob '*.cmake'`*)
- the end of the configure log (*`config-<triplet>-out.log` in the buildtrees*): the enabled features have to be the seven drivers and nothing else (*JPEG, GTiff, MEM, VRT, PNG, GeoJSON, Shapefile*), and the only `GDAL_USE_*` entries that are on in `CMakeCache.txt` have to be `GEOTIFF`, `JPEG`, `JSONC`, `PNG`, `TIFF`, `ZLIB`, `SHAPELIB_INTERNAL` and `CPL_MULTIPROC_PTHREAD`
- new third-party code: folders in `third_party/`, and new probes for system headers in what is compiled (*`rg -n '__has_include' --glob '!third_party' --glob '!autotest'`*)
- whether the copies that stay vendored are still modified. `apps/argparse/README.TXT` and `frmts/zlib/contrib/infback9/README` say what they are based on, and for `infback9` the comparison is `diff -w <zlib>/contrib/infback9/infback9.c frmts/zlib/contrib/infback9/infback9.c`
- whether upstream has updated the copies that are replaced with ports to something newer than the ports have (*`git log -- third_party/fast_float third_party/libdivide gcore/sse2neon.h` in GDAL's repository*). `third_party/fast_float/PROVENANCE.TXT` is of no help there: the commit in it is one of GDAL's own, because upstream's `resync_with_upstream.sh` runs `git rev-parse HEAD` in the wrong folder
- new plain includes of the libraries that come from ports (*`zlib.h`, `tiffio.h`, `geotiff.h`, `png.h`, `jpeglib.h`, `json.h`, `proj.h` and so on*) in the sources that are compiled. A missed one fails the build, as the headers of the ports are in their own subfolders
- what `find_package()` calls for tools have appeared in `CMakeLists.txt`, `gdal.cmake` and `swig/CMakeLists.txt`, as anything built "when found" has to be switched off in the portfile
