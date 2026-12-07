# dearimgui-glad-glfw-implot

Testing vcpkg ports for [Dear ImGui](https://github.com/ocornut/imgui), [glad](https://github.com/Dav1dde/glad), [GLFW](https://glfw.org) and [ImPlot](https://github.com/epezent/implot).

## Building and running

``` sh
$ cd /path/to/dearimgui-glad-glfw-implot

$ cmake --preset vcpkg-default-triplet
$ cmake --build --preset vcpkg-default-triplet

$ echo 'In case of SHARED builds you might need to handle runtime dependencies'
$ ./install/vcpkg-default-triplet/bin/dearimgui-glad-glfw-implot
```

## Renderers

The graphics API is selected with the `RENDERER` option, which also selects the matching feature of `vcpkg.json` (*so Dear ImGui gets built with that renderer backend*):

| `RENDERER` | Platforms | Feature |
|-|-|-|
| `OpenGL` (*default*) | all | `opengl`, with glad |
| `Vulkan` | all, Vulkan headers and loader come from the system: the [Vulkan SDK](https://vulkan.lunarg.com) on Windows and Mac OS (*where it runs on top of Metal with MoltenVK*), distribution packages on Linux (*`libvulkan-dev` and a Vulkan driver*) | `vulkan` |
| `Metal` | Mac OS only | `metal` |

``` sh
$ cmake --preset vcpkg-default-triplet -DRENDERER=Vulkan
```

The renderer in use is shown in the "Backends" section of the "Controls" window, together with the GLFW version that Dear ImGui's GLFW backend was compiled against (*`3501` is GLFW 3.5.1*).

The `vcpkg.json` depends on Dear ImGui without its default features, which include the OpenGL backend, so a build for one renderer does not get any other renderer backend in it. For that to work, the ports depending on Dear ImGui (*ImPlot here*) depend on it without default features too.

The application has no debug report callback for Vulkan. To check it with the validation layer (*from the Vulkan SDK or the `vulkan-validationlayers` package on Linux*), enable the layer from the environment, and it will print its messages to standard output:

``` sh
$ VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation ./install/vcpkg-default-triplet/bin/dearimgui-glad-glfw-implot
```

## Testing the working tree

`vcpkg-configuration.json` pins the registry to a pushed `baseline`, so by default this tests the ports as of that commit. To test the ports from the working tree instead, you can add them as overlay ports:

``` sh
$ cmake --preset vcpkg-default-triplet -DVCPKG_OVERLAY_PORTS="$(pwd)/../../ports"
```
