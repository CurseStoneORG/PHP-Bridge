# PHP API reference

Generated from `php/stubs/cursestone.php` by `scripts/gen_api_docs.py`
(never edited by hand). Every PHP plugin talks to the server through
these classes; the `cs\Plugin` base is what a plugin extends.

## Server

The server facade. One instance is handed to every PHP plugin
through Plugin::getServer().

### `getMotd(): string`

Server MOTD.

### `getMaxPlayers(): int`

Configured maximum player count.

### `getTps(): int`

Rolling ticks per second (0..20).

### `getMspt(): float`

Mean tick cost in milliseconds.

### `getCurrentTick(): int`

Server uptime in ticks (20 per second).

### `broadcast(string $message): void`

Chat line to every connected player.

### `dispatchCommand(string $line): bool`

Runs "/line" as the console; false when the command failed.

### `getPlayer(string $name): ?Player`

The online player with that exact name, or null.

### `getOnlinePlayers(): array`

Snapshot of every online player.

### `getWorld(string $name): ?World`

The loaded world with that name, or null.

### `getDefaultWorld(): ?World`

The default (spawn) world, or null before boot completes.

### `getWorlds(): array`

Every loaded world.

### `loadWorld(string $name,string $generator,int $seed = 0): ?World`

Loads (or returns the existing) world.

### `unloadWorld(string $name): bool`

Unloads a world (players move to the default one).

### `getScheduler(): Scheduler`

The main-thread scheduler (prefer the Plugin wrappers).

## Player

Server MOTD.
public function getMotd(): string {
}
Configured maximum player count.
public function getMaxPlayers(): int {
}
Rolling ticks per second (0..20).
public function getTps(): int {
}
Mean tick cost in milliseconds.
public function getMspt(): float {
}
Server uptime in ticks (20 per second).
public function getCurrentTick(): int {
}
Chat line to every connected player.
public function broadcast(string $message): void {
}
Runs "/line" as the console; false when the command failed.
public function dispatchCommand(string $line): bool {
}
The online player with that exact name, or null.
public function getPlayer(string $name): ?Player {
}
Snapshot of every online player.
public function getOnlinePlayers(): array {
}
The loaded world with that name, or null.
public function getWorld(string $name): ?World {
}
The default (spawn) world, or null before boot completes.
public function getDefaultWorld(): ?World {
}
Every loaded world.
public function getWorlds(): array {
}
Loads (or returns the existing) world.
public function loadWorld(string $name, string $generator, int $seed = 0): ?World {
}
Unloads a world (players move to the default one).
public function unloadWorld(string $name): bool {
}
The main-thread scheduler (prefer the Plugin wrappers).
public function getScheduler(): Scheduler {
}
}
A player. Instances are created per call and stay valid while
the player is online.

### `getName(): string`


### `getDisplayName(): string`


### `isOnline(): bool`


### `isOp(): bool`


### `setOp(bool $value): void`


### `isSneaking(): bool`

Whether the player currently holds the sneak state.

### `hasPermission(string $node): bool`


### `getHealth(): float`


### `setHealth(float $health): void`


### `getMaxHealth(): float`


### `getGamemode(): int`

0 survival, 1 creative, 2 adventure, 3 spectator.

### `setGamemode(int $gamemode): void`


### `kick(string $reason = 'disconnect.kicked'): void`

Disconnects the player with a kick screen.

### `sendMessage(string $message): void`


### `teleport(float $x,float $y,float $z): void`

Teleports to the given coordinates in the current world.

### `getWorld(): ?World`


### `getPosition(): array`


### `getYaw(): float`


### `getPitch(): float`


## World

Whether the player currently holds the sneak state.
public function isSneaking(): bool {
}
public function hasPermission(string $node): bool {
}
public function getHealth(): float {
}
public function setHealth(float $health): void {
}
public function getMaxHealth(): float {
}
0 survival, 1 creative, 2 adventure, 3 spectator.
public function getGamemode(): int {
}
public function setGamemode(int $gamemode): void {
}
Disconnects the player with a kick screen.
public function kick(string $reason = 'disconnect.kicked'): void {
}
public function sendMessage(string $message): void {
}
Teleports to the given coordinates in the current world.
public function teleport(float $x, float $y, float $z): void {
}
public function getWorld(): ?World {
}
public function getPosition(): array {
}
public function getYaw(): float {
}
public function getPitch(): float {
}
}
A loaded world.

### `getName(): string`


### `getSeed(): int`


### `getTime(): int`

World time in ticks.

### `setTime(int $ticks): void`


### `getBlockId(int $x,int $y,int $z): int`


### `getBlockData(int $x,int $y,int $z): int`


### `isRaining(): bool`


### `isThundering(): bool`


### `setWeather(int $state,int $durationTicks = 0): void`

0 clear, 1 rain, 2 thunder.

### `getDimension(): int`


### `getSpawn(): array`


### `setSpawn(float $x,float $y,float $z): void`


### `isChunkLoaded(int $chunkX,int $chunkZ): bool`


## Entity

World time in ticks.
public function getTime(): int {
}
public function setTime(int $ticks): void {
}
public function getBlockId(int $x, int $y, int $z): int {
}
public function getBlockData(int $x, int $y, int $z): int {
}
public function isRaining(): bool {
}
public function isThundering(): bool {
}
0 clear, 1 rain, 2 thunder.
public function setWeather(int $state, int $durationTicks = 0): void {
}
public function getDimension(): int {
}
public function getSpawn(): array {
}
public function setSpawn(float $x, float $y, float $z): void {
}
public function isChunkLoaded(int $chunkX, int $chunkZ): bool {
}
}
Any entity (mobs, dropped items, players). Players answer
isPlayer() and can be narrowed with Server::getPlayer(name).

### `getRuntimeId(): int`


### `getPosition(): array`


### `getYaw(): float`


### `getPitch(): float`


### `isPlayer(): bool`


## Logger

public function getPosition(): array {
}
public function getYaw(): float {
}
public function getPitch(): float {
}
public function isPlayer(): bool {
}
}
A plugin logger; lines carry the "[<plugin>]" prefix.

### `info(string $message): void`


### `warn(string $message): void`


### `error(string $message): void`


### `debug(string $message): void`

Visible only when settings.debug-mode is on.

## Config

Visible only when settings.debug-mode is on.
public function debug(string $message): void {
}
}
The plugin's flat config.yml (data_pl/<plugin>/config.yml).

### `get(string $key,string $default = ''): string`


### `getInt(string $key,int $default = 0): int`


### `getBool(string $key,bool $default = false): bool`


### `getFloat(string $key,float $default = 0.0): float`


### `set(string $key,string $value): void`

Persists only after save().

### `setInt(string $key,int $value): void`


### `setBool(string $key,bool $value): void`


### `setFloat(string $key,float $value): void`


### `has(string $key): bool`


### `remove(string $key): void`


### `save(): bool`


### `reload(): bool`

Re-reads config.yml, discarding unsaved changes.

## CommandSender

Persists only after save().
public function set(string $key, string $value): void {
}
public function setInt(string $key, int $value): void {
}
public function setBool(string $key, bool $value): void {
}
public function setFloat(string $key, float $value): void {
}
public function has(string $key): bool {
}
public function remove(string $key): void {
}
public function save(): bool {
}
Re-reads config.yml, discarding unsaved changes.
public function reload(): bool {
}
}
Whoever ran a command: the console or a player.

### `getName(): string`

"CONSOLE" or the player's username.

### `isOp(): bool`


### `isPlayer(): bool`


### `sendMessage(string $message): void`


### `hasPermission(string $node): bool`


## Scheduler

"CONSOLE" or the player's username.
public function getName(): string {
}
public function isOp(): bool {
}
public function isPlayer(): bool {
}
public function sendMessage(string $message): void {
}
public function hasPermission(string $node): bool {
}
}
The main-thread scheduler. Prefer the Plugin wrappers, which
bind tasks to the plugin for cleanup on reload.

### `scheduleDelayedTask(callable $task,int $ticks,string $pluginName): int`

Runs the callback once after $ticks ticks.

### `scheduleRepeatingTask(callable $task,int $period,string $pluginName): int`

Runs the callback every $period ticks until cancelled.

### `scheduleDelayedRepeatingTask(callable $task,int $delay,int $period,string $pluginName): int`

Runs the callback every $period ticks, first after $delay.

### `cancelTask(int $taskId,string $pluginName): bool`


## Plugin

Runs the callback once after $ticks ticks.
public function scheduleDelayedTask(callable $task, int $ticks, string $pluginName): int {
}
Runs the callback every $period ticks until cancelled.
public function scheduleRepeatingTask(callable $task, int $period, string $pluginName): int {
}
Runs the callback every $period ticks, first after $delay.
public function scheduleDelayedRepeatingTask(callable $task, int $delay, int $period,
string $pluginName): int {
}
public function cancelTask(int $taskId, string $pluginName): bool {
}
}
Base class of every PHP plugin.
A plugin lives in plugins/<Name>/ (or plugins/<Name>.phar) with a
plugin.yml (name, version, author, main, depend). The class named by
`main` extends this class; onEnable() returning false discards the
plugin. Listeners, commands and tasks registered through the helpers
here are cleaned up automatically on /plugins reload and shutdown.

### `getName(): string`

The plugin.yml name.

### `getVersion(): string`


### `getAuthor(): string`


### `isEnabled(): bool`

True between successful onEnable() and onDisable().

### `getLogger(): Logger`

The plugin's "[<name>]" logger.

### `getConfig(): Config`

The plugin's config.yml.

### `getDataFolder(): string`

The plugin's data folder (data_pl/<name>), created on load.

### `getServer(): Server`


### `listen(string $event,callable $handler,int $priority = 2,bool $ignoreCancelled = false): void`

Adds a listener for an event class name
(e.g. 'PlayerJoinEvent').
$priority is 0 LOWEST .. 5 MONITOR (default 2 NORMAL). Handlers
with equal priority fire in registration order.

### `registerCommand(string $name,callable $run,string $description = '',string $permission = ''): bool`

Registers "/name" owned by this plugin.
The callback receives (CommandSender $sender, string $label,
array $args) and empty permissions mean public.

### `scheduleDelayedTask(callable $task,int $ticks): int`

Runs the callback once after $ticks ticks. Returns the task id.

### `scheduleRepeatingTask(callable $task,int $period): int`

Runs the callback every $period ticks. Returns the task id.

### `scheduleDelayedRepeatingTask(callable $task,int $delay,int $period): int`

Runs the callback every $period ticks, first after $delay.

### `cancelTask(int $taskId): bool`

Cancels a task scheduled by this plugin.

### `onEnable(): bool`

Return false to refuse enabling (the plugin is discarded).

### `onDisable(): void`

Undo listeners, commands and tasks here; called on reload
and shutdown. The helpers above clean up automatically.

## Bridge

The plugin.yml name.
public function getName(): string {
}
public function getVersion(): string {
}
public function getAuthor(): string {
}
True between successful onEnable() and onDisable().
public function isEnabled(): bool {
}
The plugin's "[<name>]" logger.
public function getLogger(): Logger {
}
The plugin's config.yml.
public function getConfig(): Config {
}
The plugin's data folder (data_pl/<name>), created on load.
public function getDataFolder(): string {
}
public function getServer(): Server {
}
Adds a listener for an event class name
(e.g. 'PlayerJoinEvent').
$priority is 0 LOWEST .. 5 MONITOR (default 2 NORMAL). Handlers
with equal priority fire in registration order.
public function listen(string $event, callable $handler, int $priority = 2,
bool $ignoreCancelled = false): void {
}
Registers "/name" owned by this plugin.
The callback receives (CommandSender $sender, string $label,
array $args) and empty permissions mean public.
public function registerCommand(string $name, callable $run,
string $description = '', string $permission = ''): bool {
}
Runs the callback once after $ticks ticks. Returns the task id.
public function scheduleDelayedTask(callable $task, int $ticks): int {
}
Runs the callback every $period ticks. Returns the task id.
public function scheduleRepeatingTask(callable $task, int $period): int {
}
Runs the callback every $period ticks, first after $delay.
public function scheduleDelayedRepeatingTask(callable $task, int $delay, int $period): int {
}
Cancels a task scheduled by this plugin.
public function cancelTask(int $taskId): bool {
}
Return false to refuse enabling (the plugin is discarded).
public function onEnable(): bool {
}
Undo listeners, commands and tasks here; called on reload
and shutdown. The helpers above clean up automatically.
public function onDisable(): void {
}
}

Marked `@internal`: the bridge glue, not part of the plugin API.

### `static log(string $message): void`


### `static dataFolder(string $pluginName): string`


### `static pluginLogger(string $pluginName): Logger`


### `static pluginConfig(string $pluginName): Config`


### `static releasePlugin(string $pluginName): void`


### `static registerCommand(string $pluginName,string $name,callable $run,string $description = '',string $permission = ''): bool`


### `static markListener(string $event): void`


## Event

Base of every event. cancel() only has an effect on events
marked cancellable.

### `isCancelled(): bool`

True when some earlier handler cancelled the event.

### `cancel(): void`

Cancels the native event (cancellable events only).

## PlayerJoinEvent extends Event

True when some earlier handler cancelled the event.
public function isCancelled(): bool {
}
Cancels the native event (cancellable events only).
public function cancel(): void {
}
}
A player joined; cancelling suppresses the join broadcast only.

- public property `$player`
- public property `$message`

## PlayerQuitEvent extends Event

}
A player left; cancelling suppresses the quit broadcast only.

- public property `$player`
- public property `$message`

## PlayerChatEvent extends Event

}
A player sent a chat line.

- public property `$player`
- public property `$message`

## PlayerDeathEvent extends Event

}
A player died; cancelling suppresses the death broadcast only.

- public property `$player`
- public property `$message`

## PlayerMoveEvent extends Event

}
A player moved one position update.

- public property `$player`
- public property `$fromX`
- public property `$fromY`
- public property `$fromZ`
- public property `$toX`
- public property `$toY`
- public property `$toZ`

## PlayerTeleportEvent extends Event

}
A player teleport (world switches fire it too).

- public property `$player`
- public property `$fromX`
- public property `$fromY`
- public property `$fromZ`
- public property `$toX`
- public property `$toY`
- public property `$toZ`

## PlayerRespawnEvent extends Event

}
A player respawned.

- public property `$player`
- public property `$respawnX`
- public property `$respawnY`
- public property `$respawnZ`

## PlayerInteractEvent extends Event

}
A player interacted with a block or the air.

- public property `$player`
- public property `$action`
- public property `$blockX`
- public property `$blockY`
- public property `$blockZ`
- public property `$face`
- public property `$item`

## PlayerToggleSneakEvent extends Event

}
A player toggled the sneak state.

- public property `$player`
- public property `$state`

## PlayerToggleSprintEvent extends Event

}
A player toggled the sprint state.

- public property `$player`
- public property `$state`

## PlayerGamemodeChangeEvent extends Event

}
A player's gamemode changed.

- public property `$player`
- public property `$oldGamemode`
- public property `$newGamemode`

## PlayerItemHeldEvent extends Event

}
A player selected another hotbar slot.

- public property `$player`
- public property `$slot`
- public property `$hotbarSlot`
- public property `$item`

## PlayerInteractEntityEvent extends Event

}
A player interacted with an entity.

- public property `$player`
- public property `$target`
- public property `$targetEid`
- public property `$targetType`
- public property `$action`

## PlayerDropItemEvent extends Event

}
A player dropped an item stack.

- public property `$player`
- public property `$item`

## BlockBreakEvent extends Event

}
A player broke a block.

- public property `$player`
- public property `$pos`
- public property `$blockId`

## BlockPlaceEvent extends Event

}
A player placed a block.

- public property `$player`
- public property `$pos`
- public property `$blockId`

## EntityDamageEvent extends Event

}
An entity received damage. The cause integer maps the native
DamageCause enum order.

- public property `$entity`
- public property `$amount`
- public property `$cause`
- public property `$victimEid`
- public property `$victimType`

## EntityDamageByEntityEvent extends Event

}
An entity received damage from another entity.

- public property `$entity`
- public property `$amount`
- public property `$cause`
- public property `$victimEid`
- public property `$victimType`
- public property `$damager`

## EntityDeathEvent extends Event

}
An entity died.

- public property `$victimEid`
- public property `$victimType`
- public property `$cause`
- public property `$damager`

## EntitySpawnEvent extends Event

}
An entity spawned.

- public property `$world`
- public property `$type`
- public property `$x`
- public property `$y`
- public property `$z`
- public property `$source`

## WorldLoadEvent extends Event

}
A world finished loading.

- public property `$world`

## WorldUnloadEvent extends Event

}
A world is about to unload.

- public property `$world`

## WeatherChangeEvent extends Event

}
The weather changed.

- public property `$world`
- public property `$oldState`
- public property `$newState`

## PluginEnableEvent extends Event

}
A native plugin enabled.

- public property `$name`
- public property `$version`

## PluginDisableEvent extends Event

}
A native plugin disabled.

- public property `$name`

## InventoryOpenEvent extends Event

}
A player opened an inventory.

- public property `$who`

## InventoryCloseEvent extends Event

}
A player closed an inventory.

- public property `$who`
