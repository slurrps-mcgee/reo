# RE: Outbreak Enhanced <version> release notes

Prepare release writes the release notes itself: it takes the whole of `PATCH_NOTES.md` (the
same text the launcher's **Patch notes** window shows under its own version) and adds the build
commit, how each package starts and the `<!-- reo:requires-rebuild -->` marker. Rewrite
`PATCH_NOTES.md` for each release, with no version headings (the release title and the launcher
add the version); use this template only to check it before a run. A publish run stops if the
notes are the same as the last release's.

## The notes should cover

- **What is new**, grouped as in `PATCH_NOTES.md` (platforms, controls, camera, graphics,
  game options, online, cheats, launcher, fixes).
- **Downloads**: `RE-Outbreak-Enhanced-Windows-x64-<tag>.zip` and
  `RE-Outbreak-Enhanced-Linux-x64-<tag>.zip`, each with a `.sha256`. macOS is not shipped
  for now.
- **First setup**: extract the zip, open the launcher (`Outbreak.Launcher.exe` on Windows,
  `./Outbreak.Launcher` on Linux), choose your own File #1 NTSC-U v2.00 ISO (SLUS-20765),
  press **Build game**, then **Play**. Linux needs its build packages (REQUIREMENTS.md).
  No game files or game builds are included.
- **Before you update**: the game compiles again after updating; which games the
  packages build (File #1 only so far); anything players must keep.

## Verification and limits

State what was actually checked for this commit and what was not: CI (Linux and Windows
validation, both build scripts, the Prepare release package checks) is launcher, package
and disc-free build coverage. A full game build and play from each zip on a real machine
needs a disc and is done by hand; say whether it was. Do not reuse an earlier version's
gameplay claims for changed source.
