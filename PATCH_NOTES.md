Fixes for building the game and for disk space. This is a testing prerelease: report problems
on the issue tracker.

## Fixes

- Building the game uses fewer compile jobs when free memory is short, so a build no longer runs the computer out of memory.
- The launcher no longer fills the disk over time: it keeps the newest 40 session logs, and after an update builds, it removes the older version's copy of the game source (about 10 GB). On Windows it keeps the newest three copies of the game program.

## Launcher

- Patch notes shows this version's notes. **Older versions** opens the notes of earlier versions on the Releases page.

## Before you update

- The game is compiled again after this update. Once that build succeeds, the launcher removes the previous version's copy of the game source, which frees about 10 GB.
