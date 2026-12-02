# Maintainer notes

## Version

The port is versioned by the date of the upstream commit, the same way as `stb` (*`2026.11.17` for a commit from 2026-11-17*). The repository has no tags, and the version number in the first line of `stb_image_resize2.h` (*`v2.51` as of `2026.11.17`*) is deliberately not used, as upstream is not trusted to keep that numbering consistent.

## Installation

The header used to be a part of `stb`, until upstream moved it into its own repository (*`nothings/stb` commit `db69a22`, 2026-10-19*). It is installed into `include/stb/` (*`PROJECT_INCLUDES_NAME_FOR_PACKAGE`*), so consumers still include it as `<stb/stb_image_resize2.h>`, as when `stb` provided it. The package is `stb-image-resize`, and the target is exported as `stb::image-resize`, next to `stb::stb` from the `stb` port. As in `xz` (*`xz::lzma`*), the target itself is called `image-resize` and is listed in `PROJECT_TARGETS_TO_INSTALL`, with `PROJECT_NAMESPACE_FOR_PACKAGE` set to `stb`.

The target name is also the default file name of a library's binaries. That makes no difference while the port is header-only (*an `INTERFACE` target, no binaries*), but if the port ever compiles the implementation into a library, it needs `OUTPUT_NAME stb-image-resize`, otherwise the files would be called `libimage-resize.a`, `image-resize.lib` and so on, without the `stb`.
