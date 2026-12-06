<?php
/* CurseStone PHP-Bridge API stub.
 *
 * IDE-only file: the runtime classes are registered by the C++ side of
 * the PHPBridge plugin. This stub mirrors exactly what the bridge binds;
 * docs/php-api.md is generated from it by scripts/gen_api_docs.py.
 */

declare(strict_types=1);

namespace cs {

/**
 * @brief The server facade. One instance is handed to every PHP plugin
 * through Plugin::getServer().
 */
final class Server {
    /** @brief Server MOTD. */
    public function getMotd(): string {
    }

    /** @brief Configured maximum player count. */
    public function getMaxPlayers(): int {
    }

    /** @brief Rolling ticks per second (0..20). */
    public function getTps(): int {
    }

    /** @brief Mean tick cost in milliseconds. */
    public function getMspt(): float {
    }

    /** @brief Server uptime in ticks (20 per second). */
    public function getCurrentTick(): int {
    }

    /** @brief Chat line to every connected player. */
    public function broadcast(string $message): void {
    }

    /** @brief Runs "/line" as the console; false when the command failed. */
    public function dispatchCommand(string $line): bool {
    }

    /** @brief The online player with that exact name, or null. */
    public function getPlayer(string $name): ?Player {
    }

    /** @brief Snapshot of every online player. */
    public function getOnlinePlayers(): array {
    }

    /** @brief The loaded world with that name, or null. */
    public function getWorld(string $name): ?World {
    }

    /** @brief The default (spawn) world, or null before boot completes. */
    public function getDefaultWorld(): ?World {
    }

    /** @brief Every loaded world. */
    public function getWorlds(): array {
    }

    /**
     * @brief Loads (or returns the existing) world.
     * @return The world, or null on failure.
     */
    public function loadWorld(string $name, string $generator, int $seed = 0): ?World {
    }

    /** @brief Unloads a world (players move to the default one). */
    public function unloadWorld(string $name): bool {
    }

    /** @brief The main-thread scheduler (prefer the Plugin wrappers). */
    public function getScheduler(): Scheduler {
    }
}

/**
 * @brief A player. Instances are created per call and stay valid while
 * the player is online.
 */
final class Player {
    public function getName(): string {
    }

    public function getDisplayName(): string {
    }

    public function isOnline(): bool {
    }

    public function isOp(): bool {
    }

    public function setOp(bool $value): void {
    }

    /** @brief Whether the player currently holds the sneak state. */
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

    /** @brief 0 survival, 1 creative, 2 adventure, 3 spectator. */
    public function getGamemode(): int {
    }

    public function setGamemode(int $gamemode): void {
    }

    /** @brief Disconnects the player with a kick screen. */
    public function kick(string $reason = 'disconnect.kicked'): void {
    }

    public function sendMessage(string $message): void {
    }

    /** @brief Teleports to the given coordinates in the current world. */
    public function teleport(float $x, float $y, float $z): void {
    }

    public function getWorld(): ?World {
    }

    /** @return array{x: float, y: float, z: float} */
    public function getPosition(): array {
    }

    public function getYaw(): float {
    }

    public function getPitch(): float {
    }
}

/**
 * @brief A loaded world.
 */
final class World {
    public function getName(): string {
    }

    public function getSeed(): int {
    }

    /** @brief World time in ticks. */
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

    /** @brief 0 clear, 1 rain, 2 thunder. */
    public function setWeather(int $state, int $durationTicks = 0): void {
    }

    public function getDimension(): int {
    }

    /** @return array{x: float, y: float, z: float} */
    public function getSpawn(): array {
    }

    public function setSpawn(float $x, float $y, float $z): void {
    }

    public function isChunkLoaded(int $chunkX, int $chunkZ): bool {
    }
}

/**
 * @brief Any entity (mobs, dropped items, players). Players answer
 * isPlayer() and can be narrowed with Server::getPlayer(name).
 */
final class Entity {
    public function getRuntimeId(): int {
    }

    /** @return array{x: float, y: float, z: float} */
    public function getPosition(): array {
    }

    public function getYaw(): float {
    }

    public function getPitch(): float {
    }

    public function isPlayer(): bool {
    }
}

/**
 * @brief A plugin logger; lines carry the "[<plugin>]" prefix.
 */
final class Logger {
    public function info(string $message): void {
    }

    public function warn(string $message): void {
    }

    public function error(string $message): void {
    }

    /** @brief Visible only when settings.debug-mode is on. */
    public function debug(string $message): void {
    }
}

/**
 * @brief The plugin's flat config.yml (data_pl/<plugin>/config.yml).
 */
final class Config {
    public function get(string $key, string $default = ''): string {
    }

    public function getInt(string $key, int $default = 0): int {
    }

    public function getBool(string $key, bool $default = false): bool {
    }

    public function getFloat(string $key, float $default = 0.0): float {
    }

    /** @brief Persists only after save(). */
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

    /** @brief Re-reads config.yml, discarding unsaved changes. */
    public function reload(): bool {
    }
}

/**
 * @brief Whoever ran a command: the console or a player.
 */
final class CommandSender {
    /** @brief "CONSOLE" or the player's username. */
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

/**
 * @brief The main-thread scheduler. Prefer the Plugin wrappers, which
 * bind tasks to the plugin for cleanup on reload.
 */
final class Scheduler {
    /**
     * @brief Runs the callback once after $ticks ticks.
     * @return The task id, or 0 on failure.
     */
    public function scheduleDelayedTask(callable $task, int $ticks, string $pluginName): int {
    }

    /**
     * @brief Runs the callback every $period ticks until cancelled.
     * @return The task id, or 0 on failure.
     */
    public function scheduleRepeatingTask(callable $task, int $period, string $pluginName): int {
    }

    /**
     * @brief Runs the callback every $period ticks, first after $delay.
     * @return The task id, or 0 on failure.
     */
    public function scheduleDelayedRepeatingTask(callable $task, int $delay, int $period,
                                                 string $pluginName): int {
    }

    public function cancelTask(int $taskId, string $pluginName): bool {
    }
}

/**
 * @brief Base class of every PHP plugin.
 *
 * A plugin lives in plugins/<Name>/ (or plugins/<Name>.phar) with a
 * plugin.yml (name, version, author, main, depend). The class named by
 * `main` extends this class; onEnable() returning false discards the
 * plugin. Listeners, commands and tasks registered through the helpers
 * here are cleaned up automatically on /plugins reload and shutdown.
 */
abstract class Plugin {
    /** @brief The plugin.yml name. */
    public function getName(): string {
    }

    public function getVersion(): string {
    }

    public function getAuthor(): string {
    }

    /** @brief True between successful onEnable() and onDisable(). */
    public function isEnabled(): bool {
    }

    /** @brief The plugin's "[<name>]" logger. */
    public function getLogger(): Logger {
    }

    /** @brief The plugin's config.yml. */
    public function getConfig(): Config {
    }

    /** @brief The plugin's data folder (data_pl/<name>), created on load. */
    public function getDataFolder(): string {
    }

    public function getServer(): Server {
    }

    /**
     * @brief Adds a listener for an event class name
     * (e.g. 'PlayerJoinEvent').
     *
     * $priority is 0 LOWEST .. 5 MONITOR (default 2 NORMAL). Handlers
     * with equal priority fire in registration order.
     */
    public function listen(string $event, callable $handler, int $priority = 2,
                           bool $ignoreCancelled = false): void {
    }

    /**
     * @brief Registers "/name" owned by this plugin.
     *
     * The callback receives (CommandSender $sender, string $label,
     * array $args) and empty permissions mean public.
     */
    public function registerCommand(string $name, callable $run,
                                    string $description = '', string $permission = ''): bool {
    }

    /** @brief Runs the callback once after $ticks ticks. Returns the task id. */
    public function scheduleDelayedTask(callable $task, int $ticks): int {
    }

    /** @brief Runs the callback every $period ticks. Returns the task id. */
    public function scheduleRepeatingTask(callable $task, int $period): int {
    }

    /** @brief Runs the callback every $period ticks, first after $delay. */
    public function scheduleDelayedRepeatingTask(callable $task, int $delay, int $period): int {
    }

    /** @brief Cancels a task scheduled by this plugin. */
    public function cancelTask(int $taskId): bool {
    }

    /** @brief Return false to refuse enabling (the plugin is discarded). */
    public function onEnable(): bool {
    }

    /** @brief Undo listeners, commands and tasks here; called on reload
     *  and shutdown. The helpers above clean up automatically. */
    public function onDisable(): void {
    }
}

/**
 * @internal Bridge glue; PHP plugins never touch this.
 */
final class Bridge {
    public static function log(string $message): void {
    }

    public static function dataFolder(string $pluginName): string {
    }

    public static function pluginLogger(string $pluginName): Logger {
    }

    public static function pluginConfig(string $pluginName): Config {
    }

    public static function releasePlugin(string $pluginName): void {
    }

    public static function registerCommand(string $pluginName, string $name, callable $run,
                                           string $description = '',
                                           string $permission = ''): bool {
    }

    public static function markListener(string $event): void {
    }
}

} // namespace cs

namespace cs\event {

/**
 * @brief Base of every event. cancel() only has an effect on events
 * marked cancellable.
 */
abstract class Event {
    /** @brief True when some earlier handler cancelled the event. */
    public function isCancelled(): bool {
    }

    /** @brief Cancels the native event (cancellable events only). */
    public function cancel(): void {
    }
}

/**
 * @brief A player joined; cancelling suppresses the join broadcast only.
 * @property Player $player
 * @property string $message
 */
final class PlayerJoinEvent extends Event {
    /** @var Player */ public $player;
    /** @var string */ public $message;
}

/**
 * @brief A player left; cancelling suppresses the quit broadcast only.
 * @property Player $player
 * @property string $message
 */
final class PlayerQuitEvent extends Event {
    /** @var Player */ public $player;
    /** @var string */ public $message;
}

/**
 * @brief A player sent a chat line.
 * @property Player $player
 * @property string $message
 */
final class PlayerChatEvent extends Event {
    /** @var Player */ public $player;
    /** @var string */ public $message;
}

/**
 * @brief A player died; cancelling suppresses the death broadcast only.
 * @property Player $player
 * @property string $message
 */
final class PlayerDeathEvent extends Event {
    /** @var Player */ public $player;
    /** @var string */ public $message;
}

/**
 * @brief A player moved one position update.
 * @property Player $player
 * @property float $fromX @property float $fromY @property float $fromZ
 * @property float $toX @property float $toY @property float $toZ
 */
final class PlayerMoveEvent extends Event {
    /** @var Player */ public $player;
    /** @var float */ public $fromX;
    /** @var float */ public $fromY;
    /** @var float */ public $fromZ;
    /** @var float */ public $toX;
    /** @var float */ public $toY;
    /** @var float */ public $toZ;
}

/**
 * @brief A player teleport (world switches fire it too).
 * @property Player $player
 * @property float $fromX @property float $fromY @property float $fromZ
 * @property float $toX @property float $toY @property float $toZ
 */
final class PlayerTeleportEvent extends Event {
    /** @var Player */ public $player;
    /** @var float */ public $fromX;
    /** @var float */ public $fromY;
    /** @var float */ public $fromZ;
    /** @var float */ public $toX;
    /** @var float */ public $toY;
    /** @var float */ public $toZ;
}

/**
 * @brief A player respawned.
 * @property Player $player
 * @property float $respawnX @property float $respawnY @property float $respawnZ
 */
final class PlayerRespawnEvent extends Event {
    /** @var Player */ public $player;
    /** @var float */ public $respawnX;
    /** @var float */ public $respawnY;
    /** @var float */ public $respawnZ;
}

/**
 * @brief A player interacted with a block or the air.
 * @property Player $player
 * @property int $action (0 left block, 1 right block, 2 left air, 3 right air, 4 physical)
 * @property int $blockX @property int $blockY @property int $blockZ
 * @property int $face
 * @property array $item {id, meta, count, nbt}
 */
final class PlayerInteractEvent extends Event {
    /** @var Player */ public $player;
    /** @var int */ public $action;
    /** @var int */ public $blockX;
    /** @var int */ public $blockY;
    /** @var int */ public $blockZ;
    /** @var int */ public $face;
    /** @var array */ public $item;
}

/**
 * @brief A player toggled the sneak state.
 * @property Player $player
 * @property bool $state (the new state)
 */
final class PlayerToggleSneakEvent extends Event {
    /** @var Player */ public $player;
    /** @var bool */ public $state;
}

/**
 * @brief A player toggled the sprint state.
 * @property Player $player
 * @property bool $state (the new state)
 */
final class PlayerToggleSprintEvent extends Event {
    /** @var Player */ public $player;
    /** @var bool */ public $state;
}

/**
 * @brief A player's gamemode changed.
 * @property Player $player
 * @property int $oldGamemode
 * @property int $newGamemode
 */
final class PlayerGamemodeChangeEvent extends Event {
    /** @var Player */ public $player;
    /** @var int */ public $oldGamemode;
    /** @var int */ public $newGamemode;
}

/**
 * @brief A player selected another hotbar slot.
 * @property Player $player
 * @property int $slot @property int $hotbarSlot
 * @property array $item {id, meta, count, nbt}
 */
final class PlayerItemHeldEvent extends Event {
    /** @var Player */ public $player;
    /** @var int */ public $slot;
    /** @var int */ public $hotbarSlot;
    /** @var array */ public $item;
}

/**
 * @brief A player interacted with an entity.
 * @property Player $player
 * @property Entity|null $target (null for mob victims, see targetEid)
 * @property int $targetEid
 * @property int $targetType
 * @property int $action
 */
final class PlayerInteractEntityEvent extends Event {
    /** @var Player */ public $player;
    /** @var Entity|null */ public $target;
    /** @var int */ public $targetEid;
    /** @var int */ public $targetType;
    /** @var int */ public $action;
}

/**
 * @brief A player dropped an item stack.
 * @property Player $player
 * @property array $item {id, meta, count, nbt}
 */
final class PlayerDropItemEvent extends Event {
    /** @var Player */ public $player;
    /** @var array */ public $item;
}

/**
 * @brief A player broke a block.
 * @property Player $player
 * @property array $pos {x, y, z}
 * @property int $blockId
 */
final class BlockBreakEvent extends Event {
    /** @var Player */ public $player;
    /** @var array */ public $pos;
    /** @var int */ public $blockId;
}

/**
 * @brief A player placed a block.
 * @property Player $player
 * @property array $pos {x, y, z}
 * @property int $blockId
 */
final class BlockPlaceEvent extends Event {
    /** @var Player */ public $player;
    /** @var array */ public $pos;
    /** @var int */ public $blockId;
}

/**
 * @brief An entity received damage. The cause integer maps the native
 * DamageCause enum order.
 * @property Entity|null $entity (null for mob victims, see victimEid)
 * @property float $amount
 * @property int $cause
 * @property int $victimEid
 * @property int $victimType
 */
final class EntityDamageEvent extends Event {
    /** @var Entity|null */ public $entity;
    /** @var float */ public $amount;
    /** @var int */ public $cause;
    /** @var int */ public $victimEid;
    /** @var int */ public $victimType;
}

/**
 * @brief An entity received damage from another entity.
 * @property Entity|null $entity
 * @property float $amount
 * @property int $cause
 * @property int $victimEid
 * @property int $victimType
 * @property Entity|null $damager
 */
final class EntityDamageByEntityEvent extends Event {
    /** @var Entity|null */ public $entity;
    /** @var float */ public $amount;
    /** @var int */ public $cause;
    /** @var int */ public $victimEid;
    /** @var int */ public $victimType;
    /** @var Entity|null */ public $damager;
}

/**
 * @brief An entity died.
 * @property int $victimEid
 * @property int $victimType
 * @property int $cause
 * @property Entity|null $damager
 */
final class EntityDeathEvent extends Event {
    /** @var int */ public $victimEid;
    /** @var int */ public $victimType;
    /** @var int */ public $cause;
    /** @var Entity|null */ public $damager;
}

/**
 * @brief An entity spawned.
 * @property string $world
 * @property int $type (protocol-84 network id)
 * @property float $x @property float $y @property float $z
 * @property string $source
 */
final class EntitySpawnEvent extends Event {
    /** @var string */ public $world;
    /** @var int */ public $type;
    /** @var float */ public $x;
    /** @var float */ public $y;
    /** @var float */ public $z;
    /** @var string */ public $source;
}

/**
 * @brief A world finished loading.
 * @property World $world
 */
final class WorldLoadEvent extends Event {
    /** @var World */ public $world;
}

/**
 * @brief A world is about to unload.
 * @property World $world
 */
final class WorldUnloadEvent extends Event {
    /** @var World */ public $world;
}

/**
 * @brief The weather changed.
 * @property World $world
 * @property int $oldState
 * @property int $newState (0 clear, 1 rain, 2 thunder)
 */
final class WeatherChangeEvent extends Event {
    /** @var World */ public $world;
    /** @var int */ public $oldState;
    /** @var int */ public $newState;
}

/**
 * @brief A native plugin enabled.
 * @property string $name
 * @property string $version
 */
final class PluginEnableEvent extends Event {
    /** @var string */ public $name;
    /** @var string */ public $version;
}

/**
 * @brief A native plugin disabled.
 * @property string $name
 */
final class PluginDisableEvent extends Event {
    /** @var string */ public $name;
}

/**
 * @brief A player opened an inventory.
 * @property Player $who
 */
final class InventoryOpenEvent extends Event {
    /** @var Player */ public $who;
}

/**
 * @brief A player closed an inventory.
 * @property Player $who
 */
final class InventoryCloseEvent extends Event {
    /** @var Player */ public $who;
}

} // namespace cs\event
