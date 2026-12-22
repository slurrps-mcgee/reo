# Prerelease packaging

Releases are built and published by the **Prepare release** workflow
([CI](CI.md#releases)). Every package compiles the game from source on the player's
computer ([local builds](LOCAL_BUILDS.md)); no game build is prepared or uploaded.

## Before a run

1. Set `DefaultVersion` in `launcher/Updates.cs` to the numeric version of the tag
   (`2.0.0` for `v2.0.0-rc1`).
2. Add a `## <tag> ...` section to `PATCH_NOTES.md`; the release notes and the launcher's
   **Patch notes** popup use it.
3. Check that **Windows build script**, **Linux build script**, **Source checks**,
   **Windows launcher** and **Linux launcher** passed on the commit.
4. Build the game from the packages on real machines: extract each zip, choose an ISO,
   **Build game**, then play a room route. CI cannot do this (it has no disc).

## The run

Run **Prepare release** with **publish** off first. It writes
`RE-Outbreak-Enhanced-Windows-x64-<tag>.zip`, `RE-Outbreak-Enhanced-Linux-x64-<tag>.zip`
(macOS ships later: its job is commented out), each with a `.sha256` file,
checks each package's inventory and runs the launcher's headless UI check from the
extracted zip. Download the `RE-Outbreak-Enhanced-…zip` artifacts from the run to test them before publishing (each downloads as that one zip; ignore the `internal-…` ones).

Then run it again with **publish** on. Prereleases need a suffix (`-rc1`); stable releases
need `main`.

## Limits stated in the notes

The release notes end with the validation limits: CI does not compile the game from a
disc or rerun gameplay. Replace that with the receipts from step 4 when you have them.
