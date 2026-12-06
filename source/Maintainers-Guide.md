# Maintainers Guide

> **Fork it.** This project is a base for you to build on. I cannot support everyone, so developers are encouraged to fork it, fix the bugs they find and develop it further themselves. This guide shows how to keep a fork in sync.


For people who build, update or release the fork. The full runbook is `CUSTOM_BUILD.md`. This is the friendly summary.

> **Tell your users to back up their projects first.** Projects opened with this fork can break and may not work in official Godot
> afterwards. The project manager warns, but does not make a backup. Keep this warning in releases and docs.

## Branches

| Branch | Purpose |
| --- | --- |
| `godot-diginaat-main` | The published, default branch. It must always build and pass smoke tests |
| `dev` | Day-to-day work. Merge into main only after build and tests pass, using `--ff-only` |
| Feature branches (for example `dev-pt`) | Larger steps, merged into `dev` when finished |

Never push to the `nvidia` remote.

## Where the code comes from

| Remote | Source | How it is combined |
| --- | --- | --- |
| `upstream` | godotengine/godot `master` | Merged as git history |
| `nvidia` | NVIDIA-RTX/godot | Merged as git history |
| `physx` | uno1982/godot `feature/physx5-module` | **Only `modules/godot_physx/`** is taken, 3-way patched, never overwritten |

## "Sync upstream with diginaat"

The standing name for updating from upstream. The golden rule: **upstream is added on top of the fork. The fork is never replaced.**
Every fork change must still work afterwards, and a lost or broken feature means the sync failed.

1. Start clean (`git status` empty) and save a patch.
2. Fetch `upstream`, `nvidia`, `physx`.
3. See what is new. 4. Back up with `git branch backup/pre-sync-<date>`.
5. `git merge --no-ff upstream/master`. 6. Merge NVIDIA if it has new commits.
7. Apply PhysX module changes as a 3-way patch.
8. Build with `-k` and fix all errors in one pass.
9. Smoke test. Both must pass.
10. Commit, then update the sync state log.
11. Publish: `git push origin godot-diginaat-main`. Check that no private paths are in tracked files first.

**Conflict rules.** Never take one side wholesale. Check for silent duplicates. If the shader container layout changes, bump
`CONTAINER_VERSION`. After the merge, re-check the "Fork-specific code to preserve" list in `CUSTOM_BUILD.md`.

## Build and test (Windows)

```
devtools\setup\setup_dev_windows.ps1 -Build   # new PC, one go
devtools\build\build.ps1 -KeepGoing           # editor
devtools\build\build.ps1 -Mono                # .NET editor
devtools\build\build.ps1 -Target templates    # export templates
devtools\test\smoke.ps1                       # PhysX, path tracer, DDGI checks
```

Use PowerShell or cmd, not Git Bash. All builds use `production=yes`. Clone into a short folder (MSVC path limit).

## Versioning

`CUSTOM_VERSION` holds `MAJOR.MINOR.PATCH`. **Major:** breaks projects or removes a feature. **Minor:** a new feature, or a new Godot
minor. **Patch:** fixes and syncs. Bump it in the commit that prepares a release, and never reuse a number.

## Releasing

1. Build all six outputs: `build.ps1 -Target release`. 2. Run `smoke.ps1` (and `-Mono`).
3. Package with `package_editor_win64.ps1` and `package_templates_win64.ps1` (add `-Mono`).
4. Tag `godot<major>.<minor>-<status>-diginaat-physx-v<own>`.

Never publish a zip that contains NVIDIA's DLSS files (`-WithNvidiaRuntime` is for private use).

## Licenses

Godot and the fork's changes: MIT. PhysX, Blast and Flow: BSD-3-Clause. Streamline headers: MIT. DLSS and Reflex runtime DLLs:
not included, under NVIDIA's terms. See the full list of [third-party licenses](https://github.com/Diginaat/godot/blob/godot-diginaat-main/THIRD_PARTY_LICENSES.md).
