# Maintainer notes

<!-- MarkdownTOC -->

- [Local wheels](#local-wheels)
    - [Why](#why)
    - [How](#how)
    - [What follows from that](#what-follows-from-that)
- [Testing](#testing)

<!-- /MarkdownTOC -->

## Local wheels

This port is a copy of the port with the same name in microsoft/vcpkg, adapted to the code style of this registry, and its module has one addition that upstream's does not have: `x_vcpkg_get_python_packages()` installs the packages from a folder of wheels in the vcpkg downloads folder first, and goes to the package index only for what that folder does not have. The addition is the `z_vcpkg_get_python_packages_install()` function in `x_vcpkg_get_python_packages.cmake`, together with its two calls, and it has to be kept when the port is synced with upstream's again. It came with `2025-04-05#1`, so that the ports that use the module (*`dawn`, `tint`, `glad`, `mesa`*) can be built without network access.

### Why

pip keeps the wheels that it downloads in its own HTTP cache (*`~/.cache/pip/http-v2` on Linux*), so it does not download them again, but on every run it still asks the index for the list of versions of every package (*`/simple/<name>/`, which PyPI lets it cache for 10 minutes only*), and it has no mode that would install from that cache without the index. So without network access the installation fails, even when all the wheels are cached: on 2026-12-21, with `packaging`, `mako` and `pyyaml` in pip's cache from a run a few minutes earlier, `pip wheel packaging mako pyyaml` (*pip 25.1.1, Python 3.13.5*) behind a closed proxy retried `/simple/packaging/` until it gave up, and failed with `No matching distribution found for packaging`.

What did not fit:

- pip's `PIP_NO_INDEX` and `PIP_FIND_LINKS` environment variables make it install from a folder, but only from that folder, with no fallback to the index, and somebody has to fill the folder by hand. On Windows vcpkg also clears the environment of the build, so the variables would have to be named in `VCPKG_KEEP_ENV_VARS` too
- downloading pinned wheels with `vcpkg_download_distfile()` (*which would also put them through the asset caching*) needs one URL and SHA512 for every Python version, OS and architecture, because some of the wheels are built per interpreter and platform - MarkupSafe's is `markupsafe-3.0.4-cp313-cp313-manylinux2014_x86_64.manylinux_2_17_x86_64.manylinux_2_28_x86_64.whl` for Python 3.13 on x86_64 Linux

### How

The folder is `python-wheels/` in the vcpkg downloads folder (*`${DOWNLOADS}` in a portfile, which is `VCPKG_DOWNLOADS` when that is set, and `downloads/` in `$VCPKG_ROOT` otherwise*). For `PACKAGES` and for `REQUIREMENTS_FILE` alike, the module:

1. installs into the venv with `pip install --no-index --find-links <folder>`, so without contacting the index, and is done when that succeeds
2. otherwise runs `pip wheel` against the index (*pip's HTTP cache still applies there, and so do the `PIP_INDEX_URL` and other settings of the user*), which takes the dependencies too, and builds a wheel when only a source package fits, so that the installation from the folder never needs a build backend
3. copies the wheels that the folder does not have yet into it, under a temporary name first and then renamed, so that another build with the same downloads folder never sees an incomplete wheel (*pip ignores the files that do not end with `.whl`*)
4. installs from the folder as in step 1, and this time a failure fails the build

The logs of the port that calls the module: `pip-install-packages-<triplet>-local-{out,err}.log` for step 1 (*a failure there is expected when something is missing in the folder*), `pip-install-packages-<triplet>-download-{out,err}.log` for step 2, and `pip-install-packages-<triplet>-{out,err}.log` for step 4. For a `REQUIREMENTS_FILE` they start with `pip-install-requirements-file-` instead.

### What follows from that

- the folder is never refreshed by itself: a package that is already there is installed at that version even after the index has a newer one, until its wheel is deleted from the folder. Deleting the whole folder is always safe, the next build with network access fills it again
- a requirement that the folder cannot satisfy (*a version constraint, another Python version or platform*) goes to the index by itself, and the new wheel is added next to the ones that are there. When several fit, pip takes the newest
- the folder is filled by the builds on one machine (*with one downloads folder*): vcpkg's asset caching covers only vcpkg's own downloads, so a CI agent fills its own folder on its first build. A machine without network access can get a folder that another machine filled, as long as that one has the same Python version, OS and architecture as the builds, or the wheels can be made for it with that Python: `python -m pip wheel --wheel-dir <downloads>/python-wheels Jinja2 MarkupSafe`
- `vcpkg install --only-downloads` does not fill the folder, as the venv is created by a step that does not run in that mode
- a requirements file with direct URLs or VCS references (*`git+https://...`*) is not covered, because `pip install --no-index` cannot satisfy those from the folder. No port of this registry passes a `REQUIREMENTS_FILE`
- on Windows, when the Python is vcpkg's own one (*in `downloads/tools/`*), the module first installs pip into it with get-pip and then `virtualenv`, from the index. That part is not changed, and it should need network access only on the first build with that Python, as both stay installed there afterwards (*not verified on Windows*)

## Testing

A build without network access can be simulated on Linux with `HTTP_PROXY=http://127.0.0.1:9 HTTPS_PROXY=http://127.0.0.1:9` (*a closed port*) in the environment of `vcpkg install`: vcpkg passes the environment to the build there, and pip then fails with `Connection refused` on every request to the index, while `vcpkg_from_git()` does not need the network for a source that is already in the download cache. Build in classic mode with the registry's `ports/` as `--overlay-ports` (*a manifest build takes the port from the registry commit of its `baseline` instead*), with scratch `--x-install-root`, `--x-buildtrees-root` and `--x-packages-root`, and with `VCPKG_BINARY_SOURCES=clear`. To start from an empty folder without losing the download cache, point `VCPKG_DOWNLOADS` at a scratch folder with a symlink to the `tools/` of the real one in it. The step that the build took is printed: `Installed from the local wheels in <folder>`, or `Not everything is in <folder>, getting the wheels from the package index`.

Done that way for `2025-04-05#1` on 2026-12-21, on `x64-linux` (*Python 3.13.5 of Debian 13*):

- a scratch port calling the module with `PACKAGES packaging mako pyyaml` (*the set of `mesa`*) and with a `REQUIREMENTS_FILE` of `Jinja2`, and importing all five packages from the venv afterwards, starting with no folder: with network access both calls went to the index and filled the folder with 5 wheels, and without it both installed from the folder. With the `mako` wheel deleted, the build without network access failed in the `-download` step of the `PACKAGES` call with pip's `No matching distribution found`, while the `REQUIREMENTS_FILE` call still installed from the folder, and the build with network access added only that one wheel again
- `dawn[vulkan,glsl-writer,hlsl-writer,msl-writer,spv-writer]` 2026.12.17 without network access, with the shared download cache, which had the Jinja2 and MarkupSafe wheels already: `Installed from the local wheels in <downloads>/python-wheels`, and the build succeeded, its dependencies included (*all their sources were in the download cache*)
