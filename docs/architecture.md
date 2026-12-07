# Architecture

## Layout

```
src/
  Bridge.cpp        cs::Plugin entry point (CS_PLUGIN), lifecycle wiring
  PhpRuntime        the embedded engine: one init per process, one
                    request per server run, plugin records, PHP calls
  PhpApi            the internal cs\* classes (Server, Player, World,
                    Logger, Config, CommandSender, Scheduler,
                    EventHandle, Bridge) and the zval factories
  EventBridge       THE event table: one entry per bound event
php/
  manager.php       the bootstrap embedded into the binary: cs\Plugin
                    base class, plugin.yml parsing, the plugin manager
  stubs/            the IDE stub (single source of docs/php-api.md)
scripts/            sync_sdk, build_libphp, build_plugin, surface check,
                    API docs generator
sdk/                the portable CurseStone SDK headers this build used
                    (SDK_VERSION carries the tag)
```

## The engine lifecycle

`php_embed_init` (SINIT + MINIT + RINIT) runs exactly once per process,
inside `onLoad` of the first bridge load. The engine is built NTS and
every entry point runs on the server main thread, so nothing locks.

A `/plugins reload` calls `onDisable`, then the server `dlclose`s the
library — but the plugin is linked `-Wl,-z,nodelete`, so the library
stays resident with all of its engine state. The next `dlopen` runs
`cursestone_plugin_create` again, `onLoad` sees the engine already up and
only restarts the PHP request (`php_request_shutdown` +
`php_request_startup`) and re-runs the plugin scan.

PHP class and function tables survive a request restart (the same
semantics a FPM worker has), so the manager bootstrap is evaluated once
per process and a reload re-enables plugins on top of the still-declared
classes. Request-local state — object instances, the listener tables,
plugin statics — is reset explicitly by the manager at boot.

## The event table

Everything lives in one table in `src/EventBridge.cpp`:

```
BIND(<C++ event type>, "<PHP name>", <cancellable>, <field list>, <fill fn>)
```

- The field list drives BOTH the generated `cs\event\<Name>` class
  properties (registered at class-registration time) and the exported
  array (filled at dispatch time), so adding an event is one entry plus a
  fill function whose order matches the list.
- One native listener per event is installed once per process through
  `EventManager::listen`. It checks a listener set first: events no PHP
  plugin listens to skip the whole export path (PlayerMove fires
  constantly).
- Dispatch hands the exported fields plus an opaque `cs\EventHandle`
  (wrapping the native `Cancellable`) to the PHP manager, which builds
  the typed event object, assigns properties, and calls the listeners in
  priority order. `cancel()`/`isCancelled()` on the PHP object reach the
  native event through the handle, so after the PHP call returns the C++
  side just reads the event's own cancelled state.
- Cancellation support is chosen by a C++20 `requires` constraint, so
  non-cancellable events get no-op pointers instead of compile errors in
  the table.

## PHP plugins

`plugins/` is scanned at boot: directories with a `plugin.yml`, and
`.phar` archives with a `plugin.yml` inside (`phar://` streams). The
manifest is parsed with a minimal YAML-subset parser (scalars, dash and
inline lists, comments). `depend` lists order the enable sequence
topologically; missing or cyclic dependencies drop the plugin with a
logged reason.

The class named by `main` must extend `cs\Plugin` (the PHP-side base from
`php/manager.php`) and live under a PSR-4-like path (`main:
"Vendor\Plugin\Main"` → `<root>/Vendor/Plugin/Main.php`), the same layout
PocketMine-MP expects. `onEnable()` returning false releases the plugin
again.

Per-plugin cleanup: listeners are PHP-side tables (cleared with the
request), commands are native objects whose `owner()` tag is the plugin's
record (`SimpleCommandMap::unregisterByOwner` walks it), and scheduled
tasks are tracked as scheduler ids on the record. Releasing a record
removes all three.

## Safety rails

- PHP output (`echo`, warnings) is routed through the bridge logger, not
  stdout: the embed SAPI's `ub_write`/`log_message` hooks are replaced
  before init.
- INI defaults are installed through the SAPI `ini_defaults` hook with
  the lowest precedence: `memory_limit`, `open_basedir` (plugins folder +
  `data_pl`), `disable_functions` (exec family), `allow_url_fopen/include`
  off, `display_errors` off, `phar.readonly` off. The values come from the
  bridge plugin's own `config.yml` (`memory-limit`, `disable-functions`,
  `plugins-dir`), so operators can tune them without touching code.
- Every PHP call from C++ runs inside `zend_try`/`zend_end_try` with an
  exception check afterwards; uncaught exceptions are logged with their
  message and cleared. A bailout marks the request broken instead of
  unwinding into the server.
- Callables (listeners, commands, tasks) are owned by C++ copies guarded
  by the request-active flag: after a request shutdown nothing touches
  engine memory.

## Windows embedding

Linux and Android bake `libphp.a` into the plugin. Windows follows the
MSVC embedding model instead: the PHP build produces `php8.dll` plus
`php8embed.lib`, a static archive of the embed SAPI into which the PHP
Makefile merges the `php8.dll` import entries, and the published artifact
carries both DLLs (the server loads `PHPBridge.dll`, which loads
`php8.dll`).
