# Version bookkeeping

Evidence and precedents behind the "Versions database" section of `CLAUDE.md`. The rules live there; this file explains them.

## What `add-new-version.py` does to the index

`revParseSubfolder()` runs `git add ports/X` first and then `git diff --cached --exit-code --no-patch ports/X`. When that shows changes, it takes `git write-tree --prefix ports/X` and then runs `git reset --quiet ports/X`. Otherwise it takes `git rev-parse HEAD:ports/X`. The `add` is what makes unstaged edits count: without it the script would fall back to the committed tree. The final `reset` unstages everything in that folder, including hunks that were staged on purpose, and that is why the script runs on a copy of the index.

The temporary-index recipe from `CLAUDE.md` was cross-checked on `spng` on 2026-10-29: the `git-tree` the script wrote matched `GIT_INDEX_FILE=<copy> git add ports/spng && GIT_INDEX_FILE=<copy> git write-tree --prefix ports/spng`. The script imports only the standard library, so `python3 -I` runs it without the packages from `scripts/README.md`.

Exit codes that come up in practice:

- `9`: the port is not in `baseline.json` (a new port; add the entry by hand and use `--not-updating-baseline`)
- `11`: the baseline already has exactly that version
- `15`: that version is already in the versions file with a different `git-tree`, so the port changed after the version was added. It needs either a new `port-version` or a hand-made in-place replacement, which the script never does.
- `17`: that `git-tree` is already in the versions file, so nothing in the port folder has changed

The versions file is written before the baseline, so a failure while writing leaves a version that is merely held back from the baseline, not a baseline pointing at a missing version.

## Bump or replace in place: precedents

- `30c23a4` `[png][1.6.53] port version 1`: a fix to a pushed version. The patch change, `vcpkg.json`, `baseline.json` and the new versions entry are all in one commit.
- `e98c70a` added curl 8.23.0, and `ac856c6` replaced its `git-tree` in place two commits later, when the wolfSSL BIO patch was added.
- `9c5939f` added the `spng` port, and `dc9ed82` replaced its `git-tree` in place on the same day.
- `58096f1` added proj 9.7.0#1, and `413ae94` (`[proj][9.7.0][1] …`) replaced that entry's `git-tree` in place.
- `8dc6815` `[sqlite][3.53.1] disabled ICU feature for good, fixing DLL` replaced the `git-tree` of 3.53.1 in place, although that version had been in `origin/master` since `466b9a5` (2026-05-18). The user explicitly waived the bump there, which is the kind of exception that is theirs to make.

## What an in-place replacement does to consumers on an older baseline

Measured on 2026-12-09 with a scratch clone of this repository as a git registry and `vcpkg install --dry-run` in manifest mode, once with the baseline at the commit before the changes and once after: vcpkg takes the *version* of every port from `versions/baseline.json` at the baseline commit, but the `git-tree` of that version from the versions file at the registry's current `HEAD`. So after an in-place replacement a consumer pinned to an older baseline builds the new tree of that version, with every other port still at the versions of the old baseline.

- That is harmless while the new tree works with the old versions of what it depends on. The ports that only got their include folders fixed on 2026-12-09 were built against `decovar-vcpkg-cmake` 2025-10-22#1 for that reason, before their trees were replaced in place.
- When the new tree needs a newer version of a dependency, it has to say so with `version>=`, and that raises the dependency for the consumer's whole install. The ports that moved to `PROJECT_DEPENDENCIES_FOR_PACKAGE` on 2026-12-09 were replaced in place by the user's choice and have `"version>=": "2026-12-09"` on `decovar-vcpkg-cmake`. A consumer on an older baseline that installs one of them (`png`, for one) gets that helper, and with it the old port-versions of `xxhash`, `e57format`, `imgui-node-editor`, `mach-siegbert-vogt-dxcsa` and `dotnet-system-data-sqlite` fail on a case-sensitive file system: their old portfiles name the mixed-case folder, and `vcpkg_cmake_config_fixup()` stops with `'…/debug/share/xxHash' does not exist` (reproduced with `xxhash` 0.8.4#0). The header-only `fast-float` and `rapidjson` have no debug build for it to check, so their old port-versions pass. Moving the baseline forward fixes it.
- An older *version* is caught the same way, and without an error at build time. Measured with `yoctopuce` 2.0.62875 configured against the helper of 2026-12-09 (its compile fails in the container, so the generated files were read from the build tree): neither exported target has an include folder, because that version relied on the module's `INCLUDES DESTINATION`, and `yapiConfig.cmake` calls `find_dependency(yapi REQUIRED)`, so it looks for itself. The second comes from the template lookup: that version copies its own template beside the module and the common one into `Sources/yapi`, and the helper now reads the template only from its own folder (it is the only one of the 132 recorded trees that copy the module with a template outside the module's folder). The first is to be expected of every older version whose include folder came from the module alone, which is what the ports that got `include(GNUInstallDirs)` or an install interface on 2026-12-09 had been doing (not built). It takes a baseline or an override at such a version together with a port that raises the helper.
- A `port-version` bump has none of this: an older baseline keeps resolving to the old entry and its old tree.

## Knock-on changes in dependent ports

Link-level changes do get propagated. When `sqlite` and `curl` moved to namespaced targets, the dependents' patches were updated to match: `58096f1` and `413ae94` for proj, `b9931c7` for gdal.

Optional features that nobody uses do not get updated. That rule is in the global `CLAUDE.md`, because it covers other registries too. It came from this registry: on 2026-10-29 the user declined updating the dependents affected by the new `icu[data]` feature ("those aren't really used, I will update them myself if I'll actually need that"), and the broken `sqlite[icu]` was removed instead. That removal landed in `8dc6815`, with the waived bump described above.
