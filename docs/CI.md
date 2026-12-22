# Continuous integration

`Windows validation` runs on every pull request targeting `develop` or `main`,
on pushes to those branches, and through manual dispatch once the workflow is
on the default branch. There are no path filters on its required checks.

`Universal launcher` checks Windows, Linux and macOS and compares the Windows
launcher against the published RC1 reference. New commits cancel superseded runs
for the same pull request or branch, reducing redundant work and runner demand.
macOS jobs can still fail before starting when GitHub has insufficient hosted
ARM runner capacity; retry the affected job once capacity is available.

Pull requests retain visual-comparison captures as `launcher-parity` artifacts.
Only non-PR runs with captured results publish to `ci/parity-results`, and
cancelled runs do not publish. Fork PRs therefore never need write access to the
results branch. Artifact upload still runs after a failed comparison.

| Check | Coverage |
| --- | --- |
| Source checks | Publication-input audit, Python local-build and asset-tool tests using synthetic inputs, native pipeline-cache checks on Ubuntu |
| Windows launcher | Clean launcher/native helper build, asset-free universal-launcher checks for all 12 pages and Windows service/adapter tests, both games' audio IPC bridges, native cheat and File #2 unlock fixtures, self-contained Windows x64 folder/single-file publish, published UI checks and updater process tests |

The Windows build pins Vulkan-Headers v1.4.321 by commit. It needs only those
headers, Visual Studio/Windows SDK tools and .NET 10. It does not install the full
Vulkan SDK, initialize the patched game SDK submodule, use a GPU or load game
assets. Actions are pinned by full commit. PR jobs use read-only repository
permissions and do not receive repository secrets.

Passing runs upload `launcher-preview-win-x64`, a ZIP containing the launcher,
its .NET runtime, native helpers and notices. It is explicitly a launcher preview:
it omits the game source and cannot build or play games as a complete release
would. Reports and previews expire after seven days. Releases are published by
**Prepare release** (below).

Both `Source checks` and `Windows launcher` are required before merging PRs into
`develop` and `main`, including administrator merges. Branches must be up to date;
force pushes and branch deletion are disabled. Keep those job names stable. A normal
feature goes through a PR into `develop`; release integration goes through a PR
from `develop` into `main`. No outside approving reviewer is required for the
single-maintainer workflow.

To run Windows checks locally, use a fresh output directory:

```powershell
./tools/ci/windows.ps1 -VulkanHeaders <Vulkan-Headers-checkout> -Output <new-output-directory>
```

Full native game builds, owned-disc PCM/resource tests, interactive GPU/gameplay
checks, scenario routes and final RC1 package validation remain separate. A green
CI run establishes only the coverage above.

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
| `tag` | Version, such as `v2.0.0-rc1` or `v2.0.0`. |
| `publish` | Create the tag and the GitHub release. Off: validate-only dry run. |
| `prerelease` | A testing prerelease (requires a suffix) or stable (no suffix, branch `main`). |
| `notes` | Optional release notes. Empty: the `PATCH_NOTES.md` section whose heading starts with the tag (`## v2.0.0-rc1 ...`). CI appends the source commit and validation limits. |

The tag is created with the workflow token, so it does not start a second release
run. GitHub refuses that token a tag on a commit whose workflow files differ from
the default branch; run from the default branch, or create the tag yourself first
(`git tag v2.0.0-rc1 <commit>` and push it). A pushed tag starts nothing; the publish run
accepts an existing tag that names the selected commit.

### Common rules

A suffix (`v1.0.20-rc3`) makes a testing prerelease that is never marked Latest; no
suffix (`v1.0.20`) makes a stable release, which is refused unless the commit is on
`main`. The numeric version must match the committed launcher `DefaultVersion`
(`launcher/Updates.cs`).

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

Two more jobs build `RE-Outbreak-Enhanced-Linux-x64-<tag>.zip` (Ubuntu 24.04) and
`RE-Outbreak-Enhanced-macOS-arm64-<tag>.zip` (`macos-latest`, Apple Silicon) from the same commit,
with the same tag, version and `main` checks (`release.py package`). These players
compile the game from their own disc, so each zip holds only the launcher (published as
one self-contained file, like Windows) with its controller bridge, and
`game-source.zip`: the commit's source (`git archive`) without docs, launcher source,
examples and release tooling. `release.json` names the tag, commit and the archive's
SHA-256, and marks the launcher root; the launcher unpacks the archive into its data folder
when the player builds. No `distribution.json` is included. Each job
unzips its package and runs the launcher's headless UI check from it.

**The macOS release job is commented out for now**: it waited a long time for GitHub's
macOS arm64 runners (GitHub reports capacity constraints) and timed out. To turn it on,
uncomment `package-macos`, add it to `assemble`'s `needs` and add `--platform osx-arm64`
to the attach step. The macOS jobs here and in **Universal launcher** use `macos-latest`
(macOS 26 on Apple Silicon). On 2026-12-21 the `macos-15` and `macos-26` labels stopped receiving runners on
this repository (jobs waited 15 minutes and were cancelled without running a step) and
`macos-14` is retired; `macos-latest` started at once.

The `assemble` job then re-verifies the platform zips and their checksums and adds them to the
Windows release plan (`release.py attach`); it runs on dry runs too. Publication waits for
every enabled package. To ship without one platform, disable its job and remove its
`--platform` from the `assemble` step. The macOS launcher is not notarized, and neither
job compiles the game or runs gameplay.
