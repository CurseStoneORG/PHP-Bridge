#!/bin/sh
# sync_sdk.sh — assembles the portable SDK from a CurseStone tree and
# copies it into this repository's sdk/ folder together with SDK_VERSION.
#
# This is what the CurseStone release automation runs against the release
# tag; locally it is the way to refresh sdk/ after a CurseStone update.
#
# Usage:
#   scripts/sync_sdk.sh <cursestone-checkout> [version]
#
# <cursestone-checkout> must be a CurseStone repo tree at the tag/branch
# whose SDK is wanted; [version] defaults to the checkout's current
# `git describe` (falls back to SDK_VERSION's existing value).
set -e

SRC_DIR=$1
[ -n "$SRC_DIR" ] || {
    printf 'usage: scripts/sync_sdk.sh <cursestone-checkout> [version]\n' >&2
    exit 1
}
REPO_ROOT=$(CDPATH= cd -P "$(dirname "$0")/.." && pwd)
OUT_DIR=$(mktemp -d)
trap 'rm -rf "$OUT_DIR"' EXIT

cmake -DSRC_DIR="$SRC_DIR" -DOUT_DIR="$OUT_DIR" -P "$SRC_DIR/sdk/assemble_portable_sdk.cmake"

VERSION=${2:-}
if [ -z "$VERSION" ] && git -C "$SRC_DIR" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    VERSION=$(git -C "$SRC_DIR" describe --tags --abbrev=0 2>/dev/null || true)
fi
[ -n "$VERSION" ] || {
    printf 'error: no version given and none could be derived\n' >&2
    exit 1
}

# The SDK content is overwritten wholesale: a stale header left behind by
# a removed file would shadow the new layout.
rm -rf "$REPO_ROOT/sdk/include" "$REPO_ROOT/sdk/examples"
mkdir -p "$REPO_ROOT/sdk"
cp -R "$OUT_DIR/include" "$REPO_ROOT/sdk/include"
cp -R "$OUT_DIR/examples" "$REPO_ROOT/sdk/examples"
for f in build.sh build.bat build.ps1 README.md; do
    cp "$OUT_DIR/$f" "$REPO_ROOT/sdk/$f"
done
printf '%s\n' "$VERSION" > "$REPO_ROOT/sdk/SDK_VERSION"
printf '[sync-sdk] sdk/ refreshed to %s\n' "$VERSION"
