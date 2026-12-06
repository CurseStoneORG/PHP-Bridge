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

UNBOUND_EVENTS=$(comm -23 <(printf '%s\n' $EVENTS) <(printf '%s\n' $BOUND))

FACADE=$(grep -oE '    [A-Za-z_~][A-Za-z0-9_]*\(' \
    "$SDK_DIR/include/cursestone/Server.h" | tr -d ' (' | sort -u)
BOUND_FACADE=$(grep -oE 'PHP_METHOD\(Server, [A-Za-z_]+\)' \
    "$REPO_ROOT/src/PhpApi.cpp" | awk -F', ' '{print $2}' | tr -d ')' | sort -u)
UNBOUND_FACADE=$(comm -23 <(printf '%s\n' "$FACADE") <(printf '%s\n' "$BOUND_FACADE"))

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
