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
- Run the smallest relevant test. Launcher changes run the shared tests (`dotnet run --project launcher/cross-tests -c Release`) and the launcher's `--headless-check <folder>`. Runtime and graphics checks are listed in [tools/README.md](tools/README.md).
- Apply `.clang-format` to changed project-owned C/C++ and C#. Use `.editorconfig` for other files. Preserve include order and dependency notices.

Run `python tools/format_code.py` to check project-owned C/C++ and C#, or add
`--write` to format them. It respects `.clang-format-ignore`, generated-file
exclusions and vendored code. Dependency changes follow [the patch workflow](third_party/patches/README.md).

Run `python tools/check_repository.py` before committing publication changes. It checks the current index, not Git history or ownership rights.

## Pull requests

Explain the problem, resulting behavior, and validation. Include platform, build settings, and game revision when relevant. Distinguish measured results from expectations. Keep formatting-only changes separate from behavioral fixes.

Comments should explain an invariant, hardware rule, or non-obvious decision. Avoid narrating straightforward statements. Retain copyright, license notices, and correctness explanations.

Do not submit discs, BIOS files, extracted assets, generated game code, memory dumps, saves, private handoffs, or credentials. Use synthetic fixtures and redact local paths from logs. Contributions must be yours to submit and compatible with GPL-3.0-only; retain the original license on imported work.
