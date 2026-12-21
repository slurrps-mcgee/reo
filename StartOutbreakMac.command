#!/bin/zsh
set -eu
cd "$(dirname "$0")"
if (( $# )); then
    exec python3 tools/macos/play.py "$@"
fi
reo_launcher="$PWD/build-macos/common-launcher/Outbreak.app"
if [[ -d "$reo_launcher" ]]; then
    exec /usr/bin/open "$reo_launcher"
fi
# Release packages ship the published launcher inside the source tree.
reo_launcher="$PWD/build-launcher/osx-arm64/Outbreak.Launcher"
if [[ -x "$reo_launcher" ]]; then
    exec "$reo_launcher"
fi
print -u2 'Build the shared RC1 launcher with: python3 tools/launcher/package.py'
exit 1
