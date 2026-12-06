# PHP-Bridge

A native CurseStone plugin that embeds PHP 8.3 and lets people write
CurseStone plugins in PHP — one binary, no external PHP runtime, PHP
plugins loading out of the server's `plugins/` folder as folders or
`.phar` archives, the same shape PocketMine-MP uses.

```
plugins/
  PHPBridge.so                 <- the bridge itself (PHPBridge.dll on Windows)
  SamplePHP/
    plugin.yml                 <- name, version, author, main, depend
    SamplePHP/Main.php         <- class from `main`, extends cs\Plugin
  SamplePhar.phar              <- the same shape packed into a phar
```

## What a PHP plugin looks like

```php
use cs\Plugin;

final class Main extends Plugin {
    public function onEnable(): bool {
        $this->getLogger()->info('hello from PHP');
        $this->listen('PlayerJoinEvent', function (\cs\event\PlayerJoinEvent $e): void {
            $e->player->sendMessage('welcome!');
        });
        $this->registerCommand('hello', function (\cs\CommandSender $sender): bool {
            $sender->sendMessage('hi ' . $sender->getName());
            return true;
        });
        $this->scheduleRepeatingTask(function (): void {
            $this->getServer()->broadcast('tick');
        }, 20 * 60);
        return true;
    }
}
```

The full API is documented in [docs/php-api.md](docs/php-api.md); the IDE
stub lives at [php/stubs/cursestone.php](php/stubs/cursestone.php).

## How it works

- The bridge is a class-based CurseStone plugin (`cs::Plugin`) that embeds
  a static, non-thread-safe PHP 8.3 built with a minimal extension set
  (core, standard, date, pcre, SPL, JSON, hash, PHAR).
- A small PHP extension registered inside the plugin exposes the `cs\*`
  classes. Every event binding is one entry in a single table
  (`src/EventBridge.cpp`), which also declares the `cs\event\*` classes.
- `php_embed_init` runs once per process; a `/plugins reload` restarts the
  PHP request instead of re-initializing the engine, and the library is
  linked `-Wl,-z,nodelete` so the server's `dlclose` never unloads it.
- Every PHP exception is caught and logged; the server never unwinds.

See [docs/architecture.md](docs/architecture.md) for the details.

## Downloads

Every CurseStone release that carries the plugin SDK triggers a rebuild of
the bridge for linux-x86_64, linux-arm64, android-arm64 and
windows-x86_64; the binaries land as `PHPBridge-<cursestone-tag>-<platform>`
assets on the [Releases](../../releases) page.

## Documentation

- [docs/architecture.md](docs/architecture.md) — engine, event table, plugin lifecycle, reload safety
- [docs/php-api.md](docs/php-api.md) — generated API reference
- [docs/building.md](docs/building.md) — building locally and on CI, per platform
- [docs/automation.md](docs/automation.md) — the release automation between CurseStone and this repo

## License

The bridge code follows the licensing of the CurseStone project
(LGPL-3.0-or-later); the embedded PHP runtime carries its own PHP License.
