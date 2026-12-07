# Maintainer notes

## Version

The port is versioned by the date of the upstream commit (*`2026.11.19` for a commit from 2026-11-19*).

## Installed headers

Only `stb_image.h`, `stb_image_write.h`, `stb_rect_pack.h` and `stb_truetype.h` are installed (*the `public_headers` list in `CMakeLists.txt`*), into `include/stb/`, and the target is exported as `stb::stb`. Add more headers to that list when something needs them. `dearimgui` compiles `stb_rect_pack.h` and `stb_truetype.h` instead of its own copies (*see its `_notes.md`*), so an update of this port has to be checked against those copies too.

Upstream moved `stb_image_resize2.h` and `stb_sprintf.h` into their own repositories (*commit `db69a22`, 2026-10-19*). The copies left in `deprecated/` are frozen (*`stb_image_resize2.h` at v2.18, with a deprecation banner on top*), so don't install anything from there. `stb_image_resize2.h` comes from the `stb-image-resize` port, which installs it into the same `include/stb/`. Nothing in this registry provides `stb_sprintf.h` (*`nothings/stb_sprintf`*).
