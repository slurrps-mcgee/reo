# Contributing to RE: Outbreak Enhanced

Start with a small change and a reproducible problem. File #1 gameplay and
native co-op are active work. Four-client local movement is verified; item/door
interactions, reconnects and LAN/WAN testing remain open. File #2 support is experimental:
features land in File #1 first and are ported later.

New here? Read [the How To Bible](docs/HOW_TO_BIBLE.md) first. It explains how the game is
built from source, how the launcher works, how features get into the game, and how releases
and updates work, with examples. The [docs index](docs/README.md) lists every other document.

For this fork's working method (one small PR per section, File #1 first, where code goes,
finding game data, runtime checks) see
[docs/development/ADDING_CHANGES.md](docs/development/ADDING_CHANGES.md); every merged change
and how it was built is in [docs/development/CHANGES.md](docs/development/CHANGES.md).

## Setup and validation

- Follow the build guide for [Linux](docs/LINUX.md) or [Windows](docs/BUILDING.md). Supply your own game data locally.
- Check Git status before editing. Keep generated sources and third-party changes separate from handwritten code.
- Run the smallest relevant test. Launcher changes run the shared tests (`dotnet run --project launcher/cross-tests -c Release`) and the launcher's `--headless-check <folder>`; release tooling runs `python3 -m unittest discover -s tools/release`. Runtime and graphics checks are listed in [tools/README.md](tools/README.md).
- Before opening a pull request, build the game and the launcher and try the change by hand. [The test guide](docs/TESTING_FEATURES.md) has a section for every feature and every bug fix, with steps and expected results, a smoke test and a checklist.
- Apply `.clang-format` to changed project-owned C/C++ and C#. Use `.editorconfig` for other files. Preserve include order and dependency notices.

Run `python tools/format_code.py` to check project-owned C/C++ and C#, or add
`--write` to format them. It respects `.clang-format-ignore`, generated-file
exclusions and vendored code. Dependency changes follow [the patch workflow](third_party/patches/README.md).

Run `python tools/check_repository.py` before committing publication changes. It checks the current index, not Git history or ownership rights.

## Builds and checks within memory and disk

A full build compiles in parallel and the disc copy is about 4 GB, so a few habits keep a
machine from running out of memory or disk:

- `tools/linux/build.py` and `tools/windows/build.py` choose the number of compile jobs from
  the free memory (about 1.5 GB per job, 2 GB kept back) and print the choice. Pass `--jobs N`
  only to override it.
- Build once per checkout, then rebuild in place. Running `build.py` again rebuilds only what
  changed; for a game-only change on Linux,
  `cmake --build build-linux/game --target reo_recomp --parallel 6` is quicker.
- The disc is copied once per checkout, into `build-<os>/imports/`. A git worktree's build uses
  its main checkout's copy, and runtime checks play from that copy, so neither adds another.
- Run runtime checks as `--runtime-check` without a folder name. Every check uses `tmp/checks/`
  in the checkout, ignored by git (a worktree uses its main checkout's), printed as
  `Check folder: …`; nothing goes into `build-<os>/`. It holds the report and the last check's logs and screenshots,
  and each check starts with a fresh memory card and settings. Run one at a time: a second check
  stops with "Another check is using …". A folder name, when given, receives only `report.json`;
  `--headless-check <folder>` puts only its report and screenshots there.
- Keep large output out of `/tmp`: on many Linux systems it is held in memory. Delete a
  worktree's `build-<os>/` when you are done with the worktree.

## Workflow

1. Create a new branch from an up-to-date `main` (`feature/<name>` or `fix/<name>`).
2. Make the changes, with everything that describes them: launcher text and hints, the
   feature's page, [docs/development/CHANGES.md](docs/development/CHANGES.md),
   [the How To Bible](docs/HOW_TO_BIBLE.md) when the big picture changes, and
   [the test guide](docs/TESTING_FEATURES.md) (a section of its own for each feature and each fix,
   named with the PR, and its checklist row).
3. Log the changes in `CHANGELOG.md`, under *Unreleased*.
4. Log the changes in `PATCH_NOTES.md` only when a new release is being done: that PR rewrites
   the file as the release's notes (what players will notice, `##` sections, no version headings),
   and section 1 of the test guide ("This release") with the tests for them.
5. Log new features in `README.md`: the "What's new" table and the feature's section.
6. Create the PR (below).

The full list of what to update is in
[ADDING_CHANGES.md, section 5](docs/development/ADDING_CHANGES.md#5-what-to-update-with-each-change).

## Pull requests

Explain the problem, resulting behavior, and validation. Include platform, build settings, and game revision when relevant. Distinguish measured results from expectations. Keep formatting-only changes separate from behavioral fixes.

Comments should explain an invariant, hardware rule, or non-obvious decision. Avoid narrating straightforward statements. Retain copyright, license notices, and correctness explanations.

Do not submit discs, BIOS files, extracted assets, generated game code, memory dumps, saves, private handoffs, or credentials. Use synthetic fixtures and redact local paths from logs. Contributions must be yours to submit and compatible with GPL-3.0-only; retain the original license on imported work.
