#!/bin/sh
# check_sdk_surface.sh — compares the SDK headers against what the bridge
# binds and writes the unbound surface to the workflow summary.
#
# Non-fatal by design: new events or facade methods are report items, not
# failures. A header change that BREAKS COMPILATION fails the build in the
# plugin compile step itself, which is the real gate.
#
# Usage:
#   scripts/check_sdk_surface.sh <sdk-dir> [summary-file]
set -e

SDK_DIR=$1
[ -n "$SDK_DIR" ] || {
    printf 'usage: scripts/check_sdk_surface.sh <sdk-dir> [summary-file]\n' >&2
    exit 1
}
SUMMARY=${2:-}
REPO_ROOT=$(CDPATH= cd -P "$(dirname "$0")/.." && pwd)

EVENTS=$(find "$SDK_DIR/include/cursestone/core/event" -name '*.h' \
    -exec grep -hoE 'class CS_API [A-Za-z]+Event' {} + 2>/dev/null |
    awk '{print $3}' | sort -u)

BOUND=$(grep -oE '"[A-Za-z]+Event"' "$REPO_ROOT/src/EventBridge.cpp" | tr -d '"' | sort -u)

tmpdir=$(mktemp -d)
trap 'rm -rf "$tmpdir"' EXIT
printf '%s\n' $EVENTS > "$tmpdir/events"
printf '%s\n' $BOUND > "$tmpdir/bound"
UNBOUND_EVENTS=$(comm -23 "$tmpdir/events" "$tmpdir/bound")

FACADE=$(grep -oE '    [A-Za-z_~][A-Za-z0-9_]*\(' \
    "$SDK_DIR/include/cursestone/Server.h" | tr -d ' (' | sort -u)
BOUND_FACADE=$(grep -oE 'PHP_METHOD\(Server, [A-Za-z_]+\)' \
    "$REPO_ROOT/src/PhpApi.cpp" | awk -F', ' '{print $2}' | tr -d ')' | sort -u)
printf '%s\n' "$FACADE" > "$tmpdir/facade"
printf '%s\n' "$BOUND_FACADE" > "$tmpdir/bound_facade"
UNBOUND_FACADE=$(comm -23 "$tmpdir/facade" "$tmpdir/bound_facade")

report() {
    if [ -n "$SUMMARY" ] && [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
        cat >> "$GITHUB_STEP_SUMMARY"
    fi
    cat
}

{
    printf '## PHP-Bridge SDK surface report\n\n'
    printf 'SDK events: %s — bound: %s\n\n' \
        "$(printf '%s\n' $EVENTS | grep -c . || true)" \
        "$(printf '%s\n' $BOUND | grep -c . || true)"
    if [ -n "$UNBOUND_EVENTS" ]; then
        printf '### Events not bound yet (informational)\n\n```\n%s```\n\n' "$UNBOUND_EVENTS"
    else
        printf '### Events not bound yet: none\n\n'
    fi
    if [ -n "$UNBOUND_FACADE" ]; then
        printf '### Server facade methods not bound yet (informational)\n\n```\n%s```\n' \
            "$UNBOUND_FACADE"
    else
        printf '### Server facade methods not bound yet: none\n'
    fi
} | report
