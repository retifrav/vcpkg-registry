# Maintainer notes

## Vulkan-Headers version

The `REF` is the commit of a `vulkan-sdk-*` tag, and the version is that commit's committer date in UTC, as in `spirv-tools` (*see its `_notes.md`*): `2026.9.18` is `57f01541b3959f2528f769043396e882851a7e75` (*`vulkan-sdk-1.4.363.0` and `v1.4.363`, committed on 2026-09-18 01:40 UTC*). `vulkan-headers` at the same SDK tag has the same version, `2026.9.18`.

Upstream looks for `find_package(VulkanHeaders ${PROJECT_VERSION} CONFIG)`, that is the Vulkan-Headers of its own version, because its sources are generated from that version's `vk.xml`. The patch drops the version from that call (*and adds `REQUIRED`*), so `vcpkg.json` has a `version>=` on `vulkan-headers` instead, which has to be the version of `vulkan-headers` at the same SDK tag. That constraint exists since 2026.9.18 (*there was none before*), so update both ports together.

Since `vulkan-sdk-1.4.363.0` upstream also installs `VulkanUtilityLibrariesConfigVersion.cmake` (*`AnyNewerVersion`*), so `find_package(VulkanUtilityLibraries 1.4.363 CONFIG)` works with a version.
