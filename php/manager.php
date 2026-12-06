<?php
/* CurseStone PHP-Bridge runtime bootstrap.
 *
 * This file is embedded into the PHPBridge plugin binary and re-evaluated
 * at the start of every PHP request (one request per server run; a
 * /plugins reload restarts the request). It declares the PHP-side plugin
 * base class (cs\Plugin), the plugin.yml parser and the manager that
 * loads PHP plugins out of the server's plugins/ folder — either as a
 * folder (plugins/<Name>/plugin.yml + <main>) or as a .phar archive
 * (plugins/<Name>.phar containing plugin.yml + <main>), the same shape
 * PocketMine-MP uses.
 *
 * The C++ side calls the cursestone_* free functions below; PHP plugins
 * talk to the server through the cs\* classes registered by the C++
 * extension.
 */

declare(strict_types=1);

namespace cs {

/* Class and function tables survive a request restart, so this whole
 * bootstrap is evaluated once per process: re-running it would hit
 * "cannot redeclare". A /plugins reload restarts the request and calls
 * cursestone_boot() again on the still-declared functions. */
if (class_exists(Plugin::class, false) && function_exists('CurseStone\cursestone_boot')) {
    return;
}

/* Base class every PHP plugin extends. The manager stamps metadata and
 * hands out the bound services before onEnable() runs. */
abstract class Plugin {
    private string $name_ = '';
    private string $version_ = '';
    private string $author_ = '';
    private Logger $logger_;
    private Config $config_;
    private string $dataFolder_ = '';
    private bool $enabled_ = false;

    /** @internal Called by the manager only. */
    public function __bridgeInit(string $name, string $version, string $author,
                                 Logger $logger, Config $config, string $dataFolder): void {
        $this->name_ = $name;
        $this->version_ = $version;
        $this->author_ = $author;
        $this->logger_ = $logger;
        $this->config_ = $config;
        $this->dataFolder_ = $dataFolder;
    }

    /** @internal Called by the manager only. */
    public function __bridgeSetEnabled(bool $enabled): void {
        $this->enabled_ = $enabled;
    }

    public function getName(): string {
        return $this->name_;
    }

    public function getVersion(): string {
        return $this->version_;
    }

    public function getAuthor(): string {
        return $this->author_;
    }

    public function isEnabled(): bool {
        return $this->enabled_;
    }

    public function getLogger(): Logger {
        return $this->logger_;
    }

    public function getConfig(): Config {
        return $this->config_;
    }

    public function getDataFolder(): string {
        return $this->dataFolder_;
    }

    public function getServer(): Server {
        return \CurseStone\Manager::$server;
    }

    /** @brief Registers a chat command owned by this plugin. */
    public function registerCommand(string $name, callable $run,
                                    string $description = '', string $permission = ''): bool {
        return Bridge::registerCommand($this->name_, $name, $run, $description, $permission);
    }

    /** @brief Adds a listener for a cs\event\* event name. */
    public function listen(string $event, callable $handler, int $priority = 2,
                           bool $ignoreCancelled = false): void {
        \CurseStone\Manager::registerListener($this->name_, $event, $handler,
            max(0, min(5, $priority)), $ignoreCancelled);
    }

    /** @brief Runs the callback once after $ticks ticks. */
    public function scheduleDelayedTask(callable $task, int $ticks): int {
        return Bridge::scheduleTask($this->name_, $task, $ticks, 0);
    }

    /** @brief Runs the callback every $period ticks until cancelled. */
    public function scheduleRepeatingTask(callable $task, int $period): int {
        return Bridge::scheduleTask($this->name_, $task, 0, $period);
    }

    /** @brief Runs the callback every $period ticks, first after $delay ticks. */
    public function scheduleDelayedRepeatingTask(callable $task, int $delay, int $period): int {
        return Bridge::scheduleTask($this->name_, $task, $delay, $period);
    }

    /** @brief Cancels a task scheduled by this plugin. */
    public function cancelTask(int $taskId): bool {
        return Bridge::cancelTask($this->name_, $taskId);
    }

    public function onEnable(): bool {
        return true;
    }

    public function onDisable(): void {
    }
}
}

namespace cs\event {

/* Event base: carries the C++ handle that reaches the cancellable state
 * of the native event being dispatched. */
abstract class Event {
    /** @internal The native event handle; set per dispatch. */
    public $handle = null;

    public function cancel(): void {
        if ($this->handle !== null) {
            $this->handle->cancel();
        }
    }

    public function isCancelled(): bool {
        return $this->handle !== null && $this->handle->isCancelled();
    }
}
}

namespace CurseStone {

/* Minimal YAML subset parser for plugin.yml: top-level scalar keys, dash
 * lists and inline [a, b] lists, quoted or bare scalars, ints, floats,
 * booleans and # comments. Plugin manifests never need mappings deeper
 * than this. */
function parse_plugin_manifest(string $text): array {
    $out = [];
    $lines = preg_split('/\r\n|\r|\n/', $text);
    $currentListKey = null;
    foreach ($lines as $line) {
        $trimmed = trim($line);
        if ($trimmed === '' || $trimmed[0] === '#') {
            continue;
        }
        if ($trimmed[0] === '-' && $currentListKey !== null) {
            $out[$currentListKey][] = parse_scalar(trim(substr($trimmed, 1)));
            continue;
        }
        $sep = strpos($trimmed, ':');
        if ($sep === false) {
            continue;
        }
        $key = trim(substr($trimmed, 0, $sep), " \t\"'");
        $value = trim(substr($trimmed, $sep + 1));
        $comment = strpos($value, ' #');
        if ($comment !== false && $value[0] !== '"' && $value[0] !== "'") {
            $value = trim(substr($value, 0, $comment));
        }
        if ($value === '') {
            $currentListKey = $key;
            $out[$key] = [];
            continue;
        }
        $currentListKey = null;
        if (strlen($value) >= 2 && $value[0] === '[' && $value[strlen($value) - 1] === ']') {
            $inner = trim(substr($value, 1, -1));
            $out[$key] = $inner === '' ? [] : array_map(
                'CurseStone\parse_scalar', explode(',', $inner));
            continue;
        }
        $out[$key] = parse_scalar($value);
    }
    return $out;
}

function parse_scalar(string $raw): mixed {
    $raw = trim($raw);
    if ($raw === '') {
        return '';
    }
    $quote = $raw[0];
    if (($quote === '"' || $quote === "'") && substr($raw, -1) === $quote) {
        return substr($raw, 1, -1);
    }
    $lower = strtolower($raw);
    if ($lower === 'true' || $lower === 'on' || $lower === 'yes') {
        return true;
    }
    if ($lower === 'false' || $lower === 'off' || $lower === 'no') {
        return false;
    }
    if (preg_match('/^-?\d+$/', $raw)) {
        return (int)$raw;
    }
    if (preg_match('/^-?\d+\.\d+$/', $raw)) {
        return (float)$raw;
    }
    return $raw;
}

final class Manager {
    /** @var array<string, \cs\Plugin> */
    public static array $plugins = [];
    /** @var array<string, array<int, array{string, callable, int, bool}>> */
    public static array $listeners = [];
    /** @var array<string, array<class-string, string>> plugin name => main class => file */
    public static array $knownClasses = [];
    public static string $pluginsDir = '';
    public static \cs\Server $server;

    public static function log(string $message): void {
        \cs\Bridge::log($message);
    }

    /** @brief Scans the plugins folder, enables every valid PHP plugin in
     *  dependency order, then fires the native PluginEnableEvent hooks
     *  ordering left to the core. Returns how many plugins enabled. */
    public static function boot(string $pluginsDir, \cs\Server $server): int {
        self::$pluginsDir = $pluginsDir;
        self::$server = $server;
        // Class and function tables persist across requests (the request
        // restart only drops objects), so the manager state must reset here
        // and the bootstrap code must not be re-evaluated (redeclaration).
        self::$plugins = [];
        self::$listeners = [];

        $found = self::discover();
        $ordered = self::order($found);
        $enabled = 0;
        foreach ($ordered as $entry) {
            try {
                if (self::enablePlugin($entry['name'], $entry['descriptor'], $entry['root'],
                                       $entry['isPhar'])) {
                    $enabled++;
                }
            } catch (\Throwable $e) {
                self::log("[{$entry['name']}] failed to enable: {$e->getMessage()} at "
                    . basename($e->getFile()) . ':' . $e->getLine());
            }
        }
        return $enabled;
    }

    /** @return array<string, array{name, descriptor, mainPath, mainClass}> */
    private static function discover(): array {
        $found = [];
        $entries = @scandir(self::$pluginsDir);
        if ($entries === false) {
            return $found;
        }
        foreach ($entries as $entry) {
            if ($entry === '.' || $entry === '..') {
                continue;
            }
            $path = self::$pluginsDir . DIRECTORY_SEPARATOR . $entry;
            if (is_dir($path)) {
                $manifestPath = $path . DIRECTORY_SEPARATOR . 'plugin.yml';
            } elseif (str_ends_with(strtolower($entry), '.phar')) {
                $manifestPath = 'phar://' . $path . '/plugin.yml';
            } else {
                continue;
            }
            if (!is_file($manifestPath)) {
                continue;
            }
            $manifestText = @file_get_contents($manifestPath);
            if ($manifestText === false) {
                self::log("[$entry] unreadable plugin.yml");
                continue;
            }
            $descriptor = parse_plugin_manifest($manifestText);
            $error = self::validate($entry, $descriptor);
            if ($error !== '') {
                self::log("[$entry] $error");
                continue;
            }
            $found[strtolower($descriptor['name'])] = [
                'name' => $descriptor['name'],
                'descriptor' => $descriptor,
                'root' => $path,
                'isPhar' => is_dir($path) ? false : true,
            ];
        }
        return $found;
    }

    private static function validate(string $entry, array $d): string {
        if (!isset($d['name']) || !is_string($d['name']) || $d['name'] === '') {
            return 'plugin.yml has no name';
        }
        if (!preg_match('/^[A-Za-z0-9_\-]+$/', $d['name'])) {
            return "invalid plugin name '{$d['name']}'";
        }
        if (!isset($d['main']) || !is_string($d['main']) || $d['main'] === '') {
            return 'plugin.yml has no main';
        }
        if (!preg_match('/^[A-Za-z_\x80-\xff][A-Za-z0-9_\x80-\xff\\\\]*$/', $d['main'])) {
            return "invalid main class '{$d['main']}'";
        }
        return '';
    }

    /** @brief Topological order over the `depend` lists; unknown or cyclic
     *  dependencies drop the plugin with a logged reason. */
    private static function order(array $found): array {
        $ordered = [];
        $visiting = [];
        $done = [];
        $visit = function (string $key, array $chain) use (&$visit, $found, &$ordered, &$visiting, &$done): void {
            if (isset($done[$key])) {
                return;
            }
            if (isset($visiting[$key])) {
                self::log("[{$found[$key]['name']}] circular dependency: " . implode(' -> ', $chain));
                return;
            }
            $entry = $found[$key] ?? null;
            if ($entry === null) {
                return;
            }
            $visiting[$key] = true;
            foreach ($entry['descriptor']['depend'] ?? [] as $dep) {
                if (!is_string($dep)) {
                    continue;
                }
                $depKey = strtolower($dep);
                if (!isset($found[$depKey])) {
                    self::log("[{$entry['name']}] missing dependency $dep");
                    $done[$key] = true;
                    unset($visiting[$key]);
                    return;
                }
                $visit($depKey, array_merge($chain, [$dep]));
                if (!isset($done[$depKey])) {
                    // A dependency dropped out (cycle or missing): drop this one too.
                    unset($visiting[$key]);
                    return;
                }
            }
            unset($visiting[$key]);
            $done[$key] = true;
            $ordered[] = $entry;
        };
        foreach (array_keys($found) as $key) {
            $visit($key, []);
        }
        return $ordered;
    }

    private static function enablePlugin(string $name, array $d, string $root, bool $isPhar): bool {
        // The main class resolves PSR-4 style: Vendor\Plugin\Main ->
        // <root>/Vendor/Plugin/Main.php (the same layout pmmp expects).
        $relative = ltrim(str_replace('\\', '/', $d['main']), '/');
        if (!str_ends_with(strtolower($relative), '.php')) {
            $relative .= '.php';
        }
        $mainFile = ($isPhar ? 'phar://' . $root . '/' : $root . DIRECTORY_SEPARATOR)
            . $relative;
        if (!is_file($mainFile)) {
            self::log("[$name] main file not found: {$d['main']}");
            return false;
        }
        // Classes persist across request restarts: a /plugins reload finds
        // the main class already declared and skips the require.
        if (!class_exists($d['main'], false)) {
            require $mainFile;
        }
        if (!class_exists($d['main'], false)) {
            self::log("[$name] main file did not declare class {$d['main']}");
            return false;
        }
        if (!is_subclass_of($d['main'], \cs\Plugin::class)) {
            self::log("[$name] class {$d['main']} does not extend \cs\Plugin");
            return false;
        }

        $recordDataFolder = \cs\Bridge::dataFolder($name);
        if ($recordDataFolder === '') {
            self::log("[$name] native record refused");
            return false;
        }
        $plugin = new $d['main']();
        $plugin->__bridgeInit(
            $name,
            (string)($d['version'] ?? ''),
            (string)($d['author'] ?? ''),
            \cs\Bridge::pluginLogger($name),
            \cs\Bridge::pluginConfig($name),
            $recordDataFolder
        );
        if (!$plugin->onEnable()) {
            \cs\Bridge::releasePlugin($name);
            self::log("[$name] onEnable returned false");
            return false;
        }
        $plugin->__bridgeSetEnabled(true);
        self::$plugins[$name] = $plugin;
        self::log("enabled {$name}" . (($d['version'] ?? '') !== '' ? " v{$d['version']}" : ''));
        return true;
    }

    public static function disableAll(): void {
        foreach (array_reverse(self::$plugins) as $plugin) {
            try {
                $plugin->__bridgeSetEnabled(false);
                $plugin->onDisable();
            } catch (\Throwable $e) {
                self::log("[{$plugin->getName()}] onDisable error: {$e->getMessage()}");
            }
        }
        self::$plugins = [];
        self::$listeners = [];
    }

    public static function registerListener(string $plugin, string $event, callable $handler,
                                            int $priority, bool $ignoreCancelled): void {
        // Priority: 0 LOWEST .. 5 MONITOR, matching EventPriority. Listeners
        // with equal priority fire in registration order.
        \cs\Bridge::markListener($event);
        self::$listeners[$event][] = [$plugin, $handler, $priority, $ignoreCancelled];
        usort(self::$listeners[$event], static fn($a, $b) => $a[2] <=> $b[2]);
    }

    public static function dispatchEvent(string $name, array $fields, object $handle): void {
        $listeners = self::$listeners[$name] ?? [];
        if ($listeners === []) {
            return;
        }
        $class = 'cs\\event\\' . $name;
        if (!class_exists($class)) {
            self::log("no event class for $name");
            return;
        }
        /** @var \cs\event\Event $event */
        $event = new $class();
        $event->handle = $handle;
        foreach ($fields as $key => $value) {
            $event->{$key} = $value;
        }
        foreach ($listeners as [$plugin, $handler, $priority, $ignoreCancelled]) {
            if ($ignoreCancelled && $event->isCancelled()) {
                continue;
            }
            try {
                $handler($event);
            } catch (\Throwable $e) {
                self::log("[$plugin] $name handler error: {$e->getMessage()} at "
                    . basename($e->getFile()) . ':' . $e->getLine());
            }
        }
    }
}

function cursestone_boot(string $pluginsDir, \cs\Server $server): int {
    return Manager::boot($pluginsDir, $server);
}

function cursestone_disable_all(): void {
    Manager::disableAll();
}

function cursestone_dispatch_event(string $name, array $fields, object $handle): void {
    Manager::dispatchEvent($name, $fields, $handle);
}

function cursestone_register_listener(string $plugin, string $event, callable $handler,
                                      int $priority, bool $ignoreCancelled): void {
    Manager::registerListener($plugin, $event, $handler, $priority, $ignoreCancelled);
}

function cursestone_log(string $message): void {
    Manager::log($message);
}
}
