The control layout now follows the camera, the FPS counter tells the truth at 30 FPS, photos keep
their colours, and the built game takes about 4.6 GB less disk space. This is a testing
prerelease: the test guide on GitHub (docs/TESTING_FEATURES.md) has a test for every feature and
fix, and problems go on the issue tracker.

## Controls

- The camera decides the control layout, in the launcher (Controls > Control layout) and on the in-game MODERN SETTINGS page. Choosing Third or First person selects Modern, the only layout they offer. Choosing Fixed offers Original or Hybrid and brings back the one you used with it last. A saved Modern with the Fixed camera becomes Hybrid.
- Windows reads the controller just as each game update starts, instead of on its own timer, so a press is no longer held back for part of a frame.

## Graphics

- The FPS counter counts the new pictures shown instead of the screen's refreshes, so the 30 FPS cap reads 30 (it read 60), and a busy scene holding 30 shows as 30.
- The 30 FPS cap is the original game again on Windows: each frame is shown as drawn, without the modern camera's smoothed in-between frames. 60 and above keep them.

## Fixes

- **Build game** keeps one copy of your disc: the game build now reads the launcher's copy instead of making a second one, and it downloads only the version of each library it needs instead of their whole history. A built game takes about 4.6 GB less disk space, and the first build asks for about 8 GB free instead of 10 GB.
- Photos are saved in the colours shown on screen; they came out blue (red and blue were swapped).

## Launcher

- Feature descriptions no longer say "File #1", since File #2 will get the same features. The note at the bottom of Game options says these settings are also on the in-game MODERN SETTINGS page.

## Known issues

- The Third and First person cameras can drop below 60 FPS in busy rooms, where the Fixed camera keeps 60. A fix is planned.

## Before you update

- The game is compiled again after this update. Once that build succeeds, the launcher removes the previous version's copy of the game source, with its extra copy of the disc, which frees about 4.6 GB.
