#!/bin/sh
# build_libphp.sh — builds a static, non-thread-safe, minimal PHP 8.3
# embed library for one platform.
#
# Usage:
#   scripts/build_libphp.sh <platform> [install-dir]
#
# Platforms:
#   linux-x86_64    native build on an x86_64 Linux host
#   linux-arm64     native build on an arm64 Linux host
#   android-arm64   cross build with the Android NDK (r26c, API 24);
#                   ANDROID_NDK_ROOT must point at the NDK
#   windows-x86_64  not handled here: run scripts/build_libphp.ps1 on a
#                   Windows host (MSVC, php8.dll + php8embed.lib)
#
# The result is an installed prefix:
#   <install-dir>/lib/libphp.a        static archive linked into the plugin
#   <install-dir>/include/php/...     headers the plugin compiles against
#   <install-dir>/bin/php             CLI, used to pack .phar plugins
#
# An install dir that already contains lib/libphp.a is reused as is, so
# a CI cache restore skips the whole build. PHP_VERSION (default 8.3.15)
# is the single knob controlling which PHP is built; changing it
# invalidates caches that key on it.
#
# Only core, standard, date, pcre, SPL, JSON, hash and PHAR are enabled:
# the bridge exposes no web surface, and PHAR/hash exist so PHP plugins
# can ship as .phar archives like PocketMine-MP plugins do.
set -e

PHP_VERSION=${PHP_VERSION:-8.3.15}
PLATFORM=$1
[ -n "$PLATFORM" ] || {
    printf 'usage: scripts/build_libphp.sh <platform> [install-dir]\n' >&2
    exit 1
}

case "$PLATFORM" in
    linux-x86_64 | linux-arm64)
        [ -n "$2" ] || {
            printf 'error: install-dir required for %s\n' "$PLATFORM" >&2
            exit 1
        }
        INSTALL_DIR=$2
        CC_BIN=${CC:-cc}
        CFLAGS_BASE="-fPIC -O2"
        CONFIGURE_HOST=""
        CONFIGURE_CACHE=""
        LIBS_BASE=""
        ;;
    android-arm64)
        NDK=${ANDROID_NDK_ROOT:-$NDK_HOME}
        [ -n "$NDK" ] || {
            printf 'error: ANDROID_NDK_ROOT must point at the Android NDK\n' >&2
            exit 1
        }
        [ -n "$2" ] || {
            printf 'error: install-dir required for %s\n' "$PLATFORM" >&2
            exit 1
        }
        INSTALL_DIR=$2
        TOOLCHAIN=$NDK/toolchains/llvm/prebuilt/linux-x86_64
        CC_BIN=$TOOLCHAIN/bin/aarch64-linux-android24-clang
        # _REENTRANT keeps ext/standard on mbrlen (bionic has it) instead
        # of mblen, which bionic does not export at API 24.
        CFLAGS_BASE="-fPIC -O2 -D_REENTRANT"
        # Cross builds cannot run configure probes: pin the answers the
        # run-time checks would produce and let autoconf skip execution.
        # res_n* are not in the NDK's public bionic headers, so the resolver
        # code inside ext/standard must stay off.
        CONFIGURE_HOST="--host=aarch64-linux-android"
        CONFIGURE_CACHE="ac_cv_func_res_nsearch=no ac_cv_func_res_search=no ac_cv_func_dn_expand=no ac_cv_func_res_ninit=no"
        LIBS_BASE="-lm -ldl"
        ;;
    *)
        printf 'error: unknown platform %s (windows-x86_64 uses build_libphp.ps1)\n' "$PLATFORM" >&2
        exit 1
        ;;
esac

# configure rejects a relative --prefix, and the build runs from inside the
# PHP source tree, so the install dir must be absolute.
INSTALL_DIR=$(mkdir -p "$INSTALL_DIR" && cd "$INSTALL_DIR" && pwd)

if [ -f "$INSTALL_DIR/lib/libphp.a" ] || [ -f "$INSTALL_DIR/lib/php8embed.lib" ]; then
    printf '[libphp] reuse existing build: %s\n' "$INSTALL_DIR"
    exit 0
fi

# The source tree lives OUTSIDE the install dir: the install step wipes
# the install dir, so a work dir under it would be deleted mid-build.
WORK_DIR=${LIBPHP_WORK_DIR:-${TMPDIR:-/tmp}/libphp-build-$PLATFORM}
mkdir -p "$WORK_DIR"
TARBALL=$WORK_DIR/php-$PHP_VERSION.tar.gz
SRC_DIR=$WORK_DIR/php-$PHP_VERSION-src

fetch() {
    if command -v curl >/dev/null 2>&1; then
        curl -fsSL -o "$TARBALL" "$1"
    else
        wget -q -O "$TARBALL" "$1"
    fi
}

if [ ! -d "$SRC_DIR" ]; then
    if [ ! -f "$TARBALL" ]; then
        printf '[libphp] downloading PHP %s\n' "$PHP_VERSION"
        fetch "https://www.php.net/distributions/php-$PHP_VERSION.tar.gz" ||
            fetch "https://museum.php.net/releases/php-$PHP_VERSION.tar.gz"
    fi
    mkdir -p "$SRC_DIR"
    tar -xzf "$TARBALL" --strip-components=1 -C "$SRC_DIR"
fi

# Configure cache variables (Android resolver probes) are set before the
# configure invocation below.
if [ -n "$CONFIGURE_CACHE" ]; then
    export $CONFIGURE_CACHE
fi

# --enable-embed=static builds libphp.a whose symbols stay hidden inside
# the plugin (the plugin link passes -Wl,--exclude-libs,ALL). CLI stays
# on: it packs sample plugins into .phar archives for the smoke test.
printf '[libphp] configuring PHP %s for %s\n' "$PHP_VERSION" "$PLATFORM"
cd "$SRC_DIR"
CC=$CC_BIN \
CXX=$CC_BIN \
CFLAGS="$CFLAGS_BASE" \
CXXFLAGS="$CFLAGS_BASE" \
LIBS="$LIBS_BASE" \
./configure \
    --prefix="$INSTALL_DIR" \
    --disable-all \
    --enable-cli \
    --enable-embed=static \
    --enable-hash \
    --enable-phar \
    --without-pear \
    --disable-cgi \
    --disable-phpdbg \
    $CONFIGURE_HOST

# Android: the NDK links resolver symbols that its public headers do not
# declare, so the cross probes answer yes and ext/standard/dns.c later
# fails to compile against bionic. Force-disable the dns code path.
if [ "$PLATFORM" = "android-arm64" ]; then
    sed -i -e 's/^#define HAVE_RES_NSEARCH 1$/\/* #undef HAVE_RES_NSEARCH *\//' \
           -e 's/^#define HAVE_RES_SEARCH 1$/\/* #undef HAVE_RES_SEARCH *\//' \
           "$SRC_DIR/main/php_config.h"
    # getdtablesize() is not declared by bionic at API 24 and the call site
    # has no configuration guard, so the descriptor cap is dropped there.
    sed -i 's/^[[:space:]]*dtablesize = getdtablesize();$/\tdtablesize = INT_MAX;/' \
        "$SRC_DIR/ext/standard/php_fopen_wrapper.c"
fi

JOBS=${BUILD_JOBS:-$(nproc 2>/dev/null || echo 2)}
printf '[libphp] building with %s jobs\n' "$JOBS"
make -j"$JOBS"
rm -rf "$INSTALL_DIR"
make install
printf '[libphp] installed PHP %s (%s) into %s\n' "$PHP_VERSION" "$PLATFORM" "$INSTALL_DIR"
