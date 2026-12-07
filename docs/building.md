# Building

## Prerequisites

- A CurseStone checkout whose SDK you want to build against (see
  `sdk/SDK_VERSION` for the tree the committed `sdk/` headers came from).
- CMake (only to run `assemble_portable_sdk.cmake`; the plugin itself
  builds without it), a C++20 compiler, PHP 8.3 sources (downloaded
  automatically).

## Refresh the SDK

```sh
scripts/sync_sdk.sh /path/to/CurseStone [tag]
```

Assembles the portable SDK from the given tree and overwrites `sdk/` plus
`sdk/SDK_VERSION`. The release automation runs exactly this against the
release tag.

## Build the embedded PHP

```sh
scripts/build_libphp.sh linux-x86_64 libphp/linux-x86_64
```

Downloads PHP (version from the `PHP_VERSION` environment variable,
default 8.3.15), configures it static/NTS with the minimal extension set
and installs into the given prefix. The script skips an existing prefix,
which is what the CI cache restore relies on. Platforms:
`linux-x86_64`, `linux-arm64` (native arm64 host), `android-arm64`
(needs `ANDROID_NDK_ROOT`, NDK r26c, API 24). Windows uses
`scripts/build_libphp.ps1` from a vcvarsall x64 environment; the script
fetches the PHP SDK binary tools itself (configure.js refuses to run
without them) and produces `php8.dll` plus `php8embed.lib`.

## Build the plugin

```sh
scripts/build_plugin.sh linux-x86_64 sdk libphp/linux-x86_64 out/PHPBridge.so
```

Compiles `src/*.cpp` (embedding `php/manager.php` as a C string at build
time) and links `libphp.a` in. The link never references the server and
never passes `-Wl,--no-undefined`; `-Wl,--exclude-libs,ALL` keeps the
embedded engine's symbols private and `-Wl,-z,nodelete` keeps the library
resident across `/plugins reload`. Windows uses `scripts/build_plugin.ps1`
(cl, `/MD Release`, links `php8embed.lib` plus the host import library
`cursestone-sdk.lib` released next to CurseStone.exe, and copies
`php8.dll` next to the output).

## Run it

Drop the plugin and your PHP plugins into the server's `plugins/`
directory and start the server. The bridge logs `PHP plugins enabled: N`
after boot; each plugin logs through its own `[Name]` logger. On Windows
both `php8.dll` (from the artifact) and `cursestone-sdk.dll` (from the
server zip) must sit next to the server executable, the directory the
DLL loader searches for them.

## Checks

```sh
sh scripts/check_sdk_surface.sh sdk          # unbound events/methods (non-fatal)
python3 scripts/gen_api_docs.py --check      # fails when docs/php-api.md is stale
```

A header change that breaks compilation fails the build in the plugin
compile step itself — the surface check is informational.
