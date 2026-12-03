# Maintainer notes

## Minimal configuration

Similar to `gdal`, this project is very complex and difficult to build, mostly because of the tremendous amount of 3rd-party dependencies. So it is build in the most minimal configuration possible, where the vast majority of modules/features is disabled, and they will be getting enabled gradually based on demand.

## Package name and folders

The package, its files and the targets have upstream's names: `find_package(OpenCV CONFIG REQUIRED)` with `OpenCVConfig.cmake`, `OpenCVConfig-version.cmake` and `OpenCVModules.cmake`, and `opencv_core`, `opencv_imgcodecs` and so on (*which have no namespace*), so a consumer written for upstream's installation, for Microsoft's port or for another package manager works unchanged.

Everything is installed into `share/opencv/` (*`OPENCV_CONFIG_INSTALL_PATH` and `OPENCV_OTHER_INSTALL_PATH` in the portfile*), where CMake finds the package for `OpenCV` as well, as it matches the folder ignoring case. Up to 4.13.0#0 the config was in `share/OpenCV/` and the copyright in `share/opencv/`, two folders that differ only by case.

## Dependencies

The `imgcodecs` feature finds GDAL as `GDAL`, and the installed `OpenCVConfig.cmake` has the same lookup. The target that is linked is `GDAL::GDAL`.
