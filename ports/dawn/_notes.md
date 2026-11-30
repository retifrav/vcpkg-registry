# Maintainer notes

<!-- MarkdownTOC -->

- [Which commit to use for a new version](#which-commit-to-use-for-a-new-version)
- [Dawn and tint relations](#dawn-and-tint-relations)
    - [Skipping the Dawn build](#skipping-the-dawn-build)
- [Figuring out features](#figuring-out-features)
- [Backported GCC fixes](#backported-gcc-fixes)

<!-- /MarkdownTOC -->

## Which commit to use for a new version

It would probably be okay to just take the latest to the date commit from `main` branch, but just in case it is better to pick the lastest from one of the recent `chromium` branches. For example, on 2026-04-20 the most fresh branch was `chromium/7802`, from which the commit hash was `afd3d886e5dca11c148021ea7ccf0f221c3abb2e`.

## Dawn and tint relations

It appears that on desktop one would like to build and link both Dawn and tint (*because debugging WebGPU in "native" environment is easier*). For web, however, one technically would only need the GLSL-to-WGSL transpiler (*which is tint*), because Dawn is already built into Chrome, and any WebGPU function called from Emscripten calls directly into Chrome and not Dawn.

Even better would be to just have Dawn/WGPU (*Chrome/Firefox*) transpile shaders, so one would not need to include a transpiler in one's build, but that wasn't possible before (*and probably still isn't now*).

### Skipping the Dawn build

One might want to skip building Dawn (*so only build tint*) when targeting WebAssembly. That is controlled with the `skip-building-dawn` port feature.

## Figuring out features

It isn't(?) trivial to determine the right set of default features, as they differ per platform. I would probably suggest doing so via `features`/`default-features` in the project's `vcpkg.json`:

``` json
{
    "dependencies": [],
    "default-features":
    [
        "webgpu"
    ],
    "features":
    {
        "webgpu-with-vulkan":
        {
            "description": "WebGPU capabilities with Vulkan",
            "dependencies":
            [
                {
                    "name": "dawn",
                    "features":
                    [
                        "glsl-writer",
                        "spv-reader",
                        "spv-writer",
                        "vulkan",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "linux"
                },
                {
                    "name": "dawn",
                    "features":
                    [
                        "glsl-writer",
                        "hlsl-writer",
                        "spv-reader",
                        "spv-writer",
                        "vulkan",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "windows & !uwp"
                }
            ]
        },
        "webgpu":
        {
            "description": "WebGPU capabilities",
            "dependencies":
            [
                {
                    "name": "dawn",
                    "features":
                    [
                        "glsl-writer",
                        "spv-reader",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "linux"
                },
                {
                    "name": "dawn",
                    "features":
                    [
                        "glsl-writer",
                        "hlsl-writer",
                        "spv-reader",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "windows & !uwp"
                },
                {
                    "name": "dawn",
                    "features":
                    [
                        "msl-writer",
                        "spv-reader",
                        "wgsl-reader",
                        "wgsl-writer"
                    ],
                    "platform": "osx"
                },
                {
                    "name": "dawn",
                    "features":
                    [
                        "spv-reader",
                        "wgsl-writer"
                    ],
                    "platform": "emscripten"
                }
            ]
        }
    }
}
```

## Backported GCC fixes

`004-gcc-build-fixes.patch` backports two upstream fixes for GCC versions newer than 14, which `chromium/7802` predates. Before updating, check whether the new commit already contains them (`git merge-base --is-ancestor <fix> <new-commit>`), and drop the corresponding hunk if it does:

- `97fb4fc18c5c0ad61335f9c782460820389b2e5f` (2026-06-02), `type_matchers.h`: `MatchVec<N>` and `MatchMat<C, R>` become `constexpr`. Without it the generated `src/tint/lang/core/intrinsic/data.cc` fails with `call to non-'constexpr' function 'bool tint::core::intrinsic::MatchVec(...) [with unsigned int N = 2]' [-Winvalid-constexpr]`, an error because the project compiles with `-pedantic-errors`. It was reported on Arch Linux on 2026-11-30, and GCC 14.2 compiles the same file without the fix.
- `ityp_array.h`: `operator==` is written out instead of `= default`, because GCC fails on it when `ityp::array` is instantiated with `ObjectStore` (Dawn Wire's `PerObjectType<ObjectStore>`, which is built regardless of features). Upstream added this in `c6796264c02a635939615fe520e4dcf9fe68525d` (2026-06-02), lost it again in `88648fc0694cfe66e74cc576f1f2f60d4eb2072a` (2026-09-01) and restored it in `a37014407e3f71b82301abaaa389eaa353fed30d` (2026-09-04), so the one to check for is `a37014407e3f71b82301abaaa389eaa353fed30d`. Upstream's version is `constexpr`, which the pinned code isn't, so the backport isn't either. It was included pre-emptively: the Arch build stopped at the tint error above, so it isn't known whether that GCC actually hits this one.
