# Continuous integration

The big picture of how releases and updates fit together is in the
[How To Bible](HOW_TO_BIBLE.md#6-releases-and-ci); this page is the reference for each
workflow and job.

Four workflows check every change, two per platform:

| Workflow | Runs on | What it checks |
| --- | --- | --- |
| **Linux validation** | pull requests into `develop`/`main`, pushes to them, manual | Source checks, Server compatibility, Linux launcher |
| **Windows validation** | the same | Windows launcher |
| **Linux build script** | pushes to any branch and pull requests touching the build code | `tools/linux/build.py --check` |
| **Windows build script** | the same | `tools/windows/build.py --check` |

The validation workflows have no path filters. New commits cancel superseded runs for
the same pull request or branch.

| Check | Coverage |
| --- | --- |
| Source checks | Publication-input audit, Python local-build, release and asset-tool tests using synthetic inputs, input-layout, unlock, message-timing, netcode and pipeline-cache checks on Ubuntu |
| Server compatibility | The patched openSNAP server source: original Outbreak handlers, reliable UDP, native negotiation, legacy rooms, SQLite storage and signup |
| Linux launcher | The launcher reference contract (`tools/launcher/check_reference.py`) and shared tests, then the Linux release package built as Prepare release builds it (single-file launcher, SDL controller bridge, `game-source.zip`) and its headless UI check from the extracted zip |
| Windows launcher | Clean launcher and native helper build, headless checks of all 14 pages, Windows service and adapter tests, both games' audio IPC bridges, native cheat, display-sync, netcode and File #2 unlock fixtures, folder and single-file publish, updater process tests, then the Windows release package built as Prepare release builds it (single-file launcher, server source, `build-inputs.zip`) and its headless UI check from the extracted zip |

The launcher jobs package with `tools/release/release.py package` as a validate-only
prerelease named after the commit's version (`v2.0.0-ci`), and upload the zip itself as
the run's artifact (`RE-Outbreak-Enhanced-Linux-x64-v2.0.0-ci.zip` or the Windows one): it
downloads as that zip, not zipped again (`upload-artifact` v7, `archive: false`). Like a release, it holds the
launcher and the game source: it builds the game from a disc on the player's computer.
Reports and packages expire after seven days. Releases are published by
**Prepare release** (below).

The Windows build pins Vulkan-Headers v1.4.321 by commit. It needs only those
headers, Visual Studio/Windows SDK tools and .NET 10. It does not install the full
Vulkan SDK, initialize the patched game SDK submodule, use a GPU or load game
assets. Actions are pinned by full commit. PR jobs use read-only repository
permissions and do not receive repository secrets.

**macOS is off for now.** GitHub's macOS arm64 runners (`macos-latest`) do not pick up
this repository's jobs (GitHub reports capacity constraints). Linux validation keeps a
commented-out `macos-launcher` job, and Prepare release a commented-out `package-macos`
job; uncomment them to turn macOS back on.

Both `Source checks` and `Windows launcher` are required before merging PRs into
`develop` and `main`, including administrator merges. Branches must be up to date;
force pushes and branch deletion are disabled. Keep those job names stable: branch
protection matches checks by job name, so Source checks still counts after moving from
Windows validation to Linux validation. `Linux launcher` can be added as a required check
in the repository's branch protection settings. A normal feature goes through a PR into
`develop`; release integration goes through a PR from `develop` into `main`. No outside
approving reviewer is required for the single-maintainer workflow.

To run Windows checks locally, use a fresh output directory:

```powershell
./tools/ci/windows.ps1 -VulkanHeaders <Vulkan-Headers-checkout> -Output <new-output-directory>
```

Full native game builds, owned-disc PCM/resource tests, interactive GPU/gameplay
checks and scenario routes remain separate. A green CI run establishes only the
coverage above.

**Linux build script** (`linux-build-script.yml`) runs on `ubuntu-24.04` for pushes to any
branch and pull requests that touch `third_party/patches/`, `tools/linux/`,
`tools/macos/build.py`, `tools/local_build/`, `tools/parallel_gs_check/` or `game/native/`.
It runs the `tools/local_build` tests (the game generation the build scripts share) and
`tools/linux/build.py --check`, which clones the pinned PS2Recomp, paraLLEl-GS, Granite,
ELFIO and toml11 sources, applies the patch series and compiles everything that needs no
disc: the recompiler, the graphics library and the native gameplay libraries. A patch that
no longer applies, a bad pin or a compile error fails it. It does not compile the game,
which needs the player's disc.

**Windows build script** (`windows-build-script.yml`) runs `tools/windows/build.py --check`
on `windows-2025` for pushes to any branch and pull requests that touch the patches, the
Windows or Linux build scripts, `tools/parallel_gs_check/`, `game/native/` or `cmake/`. It
downloads the pinned tools as a player's launcher would, applies the patches and compiles
everything that needs no disc: the recompiler, the graphics library and the native
gameplay libraries.

**Prepare release** also runs both build-script workflows (`workflow_call`) on the release
commit; nothing is assembled or published unless both pass.

## Releases

Releases are manual only. They are published from a run of **Prepare release** with
**publish** ticked. Pushing a tag, merging or pushing a branch never creates a tag,
prerelease or release, and CI never moves an existing tag.

### From the Actions tab

**Actions → Prepare release → Run workflow**, pick the branch (use `main`
for a stable release), fill in the version and tick **publish**. The workflow
packages and checks the selected commit first; only after every check passed does
it create the tag on that commit and publish the release. Leave **publish** off for
a dry run that packages and checks but creates nothing.

| Input | Meaning |
| --- | --- |
| `tag` | Version, such as `v2.0.0-alpha.1` or `v2.0.0`. |
| `publish` | Create the tag and the GitHub release. Off: validate-only dry run. |
| `prerelease` | A testing prerelease (requires a suffix) or stable (no suffix, branch `main`). |

The release notes are always the whole of `PATCH_NOTES.md`, the same text the launcher's
Patch notes window shows under its own version. The file holds only the next release's notes and
is rewritten for each release, without version headings (the release title and the launcher add
the version; older versions' notes stay on their GitHub releases). CI appends the source commit
and validation limits. There is no notes box. The run's first step (`release.py prepare`, with
the workflow token to read releases) stops before anything is built when the file is empty or
has a version heading, and a publish run also stops when the notes are the same as the newest
published release's (a validate-only run only warns). Every package (the Windows zip, the Linux
zip and the AppImage) ships `PATCH_NOTES.md`, and its launcher, built in the same job from the
same commit, embeds that file, so players see only this release's notes. `release.py package`
checks the notes on both platforms, and each job's `--headless-check` of the extracted package
fails if the launcher's notes differ from the `PATCH_NOTES.md` beside it.

The tag is created with the workflow token, so it does not start a second release
run. GitHub refuses that token a tag on a commit whose workflow files differ from
the default branch; run from the default branch, or create the tag yourself first
(`git tag v2.0.0-alpha.1 <commit>` and push it). A pushed tag starts nothing; the publish run
accepts an existing tag that names the selected commit.

### Common rules

A suffix (`v2.0.0-rc3`) makes a testing prerelease that is never marked Latest; no
suffix (`v2.0.0`) makes a stable release, which is refused unless the commit is on
`main`. The numeric version must match the committed launcher `DefaultVersion`
(`launcher/Updates.cs`), so commit that first. The full release checklist is in the
[How To Bible](HOW_TO_BIBLE.md#10-making-a-release).

No package carries a game build: every platform compiles the game from source on the
player's computer. The Windows job (`package-windows`, `windows-2025`) runs the publication audit and the
release, build-script and launcher tests, publishes the single-file launcher with its
native helpers (`launcher/publish-windows.ps1`), exports the current source-only server
and runs `release.py package --platform win-x64`. That writes
`RE-Outbreak-Enhanced-Windows-x64-<tag>.zip`: the launcher, `tools/windows/build.py`'s
input as `build-inputs.zip` (the commit's source, `git archive`, named by `gameSource` in
`distribution.json`, the name 1.x updaters require), the server source, documents and a
`package-manifest.json` inventory, with a `.sha256` file. The job unzips it and runs the
launcher's headless UI check from it. It does not compile owned games or rerun gameplay;
the release notes say so. The **Windows build script** and **Linux build script** jobs in
the same run compile everything that needs no disc, and `assemble` waits for them.

The publication job runs only for a run with **publish** ticked, after
successful packaging and UI checks. It verifies that the tag still names the
validated commit, uploads to a draft release, verifies all uploaded asset hashes, then
publishes it. Published release assets are not replaced on reruns; a failed
upload can leave a draft for manual recovery. The normal token has repository
write access only in that publication job; an optional `RELEASE_TOKEN` can be
used instead.

### Linux and macOS packages

`package-linux` builds `RE-Outbreak-Enhanced-Linux-x64-<tag>.zip` (Ubuntu 24.04) from the
same commit, with the same tag, version and `main` checks (`release.py package`).
`package-macos`, commented out for now, would build `RE-Outbreak-Enhanced-macOS-arm64-<tag>.zip`
(`macos-latest`, Apple Silicon) the same way. These players
compile the game from their own disc, so each zip holds only the launcher (published as
one self-contained file, like Windows) with its controller bridge, and
`game-source.zip`: the commit's source (`git archive`) without docs, launcher source,
examples and release tooling. `release.json` names the tag, commit and the archive's
SHA-256, and marks the launcher root; the launcher unpacks the archive into its data folder
when the player builds. No `distribution.json` is included. Each job
unzips its package and runs the launcher's headless UI check from it.

The controller bridge `libReo.Platform.so` is compiled in an `ubuntu:22.04` container (glibc
2.35), and the job fails if it needs a newer glibc. `package-linux` then builds
`RE-Outbreak-Enhanced-Linux-x64-<tag>.AppImage` for [RecompLauncher](RECOMPLAUNCHER.md)
(`release.py appimage`: the zip's files in `usr/bin`, on AppImage's type-2 runtime pinned by
SHA-256). It unpacks the AppImage, runs its `AppRun` with the headless UI check, and runs
`--prepare` without a disc, which must answer `wrong-input` with exit code 2. `assemble`
installs `squashfs-tools` and `attach` checks the AppImage again (runtime, files, manifest; not
the executable bit, which the artifact download drops) before it joins the release. **Linux validation** builds and tests the AppImage the same way
and uploads it, so a pull request's AppImage can be tried in RecompLauncher.

**The macOS release job is commented out for now**: it waited a long time for GitHub's
macOS arm64 runners (GitHub reports capacity constraints) and timed out. To turn it on,
uncomment `package-macos`, add it to `assemble`'s `needs` and add `--platform osx-arm64`
to the attach step. The macOS jobs here and in **Linux validation** use `macos-latest`
(macOS 26 on Apple Silicon). On 2026-12-21 the `macos-15` and `macos-26` labels stopped receiving runners on
this repository (jobs waited 15 minutes and were cancelled without running a step) and
`macos-14` is retired; `macos-latest` started at once.

The `assemble` job then re-verifies the platform zips and their checksums and adds them to the
Windows release plan (`release.py attach`); it runs on dry runs too. Each package job
also uploads its zip as an artifact named after the file, which downloads as that one zip;
the `internal-…` artifacts only carry files between the jobs. Publication waits for
every enabled package. To ship without one platform, disable its job and remove its
`--platform` from the `assemble` step. The macOS launcher is not notarized, and neither
job compiles the game or runs gameplay.
