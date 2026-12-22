#!/bin/sh
# Start the RE: Outbreak Enhanced launcher from a Linux release package or a source checkout.
# The launcher compiles File #1 from your own disc with tools/linux/build.py (docs/LINUX.md).
set -eu
cd "$(dirname "$0")"
launcher=build-launcher/linux-x64/Outbreak.Launcher
if [ -x "$launcher" ]; then
    exec "./$launcher" "$@"
fi
echo 'Build the launcher first; see "Build and play from the launcher" in docs/LINUX.md.' >&2
exit 1
