#include "EventBridge.h"

#include "PhpApi.h"
#include "PhpRuntime.h"

#include <main/php.h>
#include <Zend/zend_API.h>

#include <cstring>
#include <set>

// winnt.h defines VOID as void, which collides with the DamageCause
// enumerator of the same name; park the macro while the SDK headers
// parse. The guard is Windows-only: GCC never defines it.
#ifdef _WIN32
#pragma push_macro("VOID")
#undef VOID
#endif

#include "math/Vector3.h"

#include "event/Cancellable.h"
#include "event/Event.h"
#include "event/EventManager.h"
#include "event/EventPriority.h"
#include "event/block/BlockBreakEvent.h"
#include "event/block/BlockPlaceEvent.h"
#include "event/entity/EntityDamageByEntityEvent.h"
#include "event/entity/EntityDamageEvent.h"
#include "event/entity/EntityDeathEvent.h"
#include "event/entity/EntitySpawnEvent.h"
#include "event/inventory/InventoryCloseEvent.h"
#include "event/inventory/InventoryOpenEvent.h"
#include "event/player/PlayerChatEvent.h"
#include "event/player/PlayerDeathEvent.h"
#include "event/player/PlayerDropItemEvent.h"
#include "event/player/PlayerGamemodeChangeEvent.h"
#include "event/player/PlayerInteractEntityEvent.h"
#include "event/player/PlayerInteractEvent.h"
#include "event/player/PlayerItemHeldEvent.h"
#include "event/player/PlayerJoinEvent.h"
#include "event/player/PlayerMoveEvent.h"
#include "event/player/PlayerQuitEvent.h"
#include "event/player/PlayerRespawnEvent.h"
#include "event/player/PlayerTeleportEvent.h"
#include "event/player/PlayerToggleSneakEvent.h"
#include "event/player/PlayerToggleSprintEvent.h"
#include "event/plugin/PluginDisableEvent.h"
#include "event/plugin/PluginEnableEvent.h"
#include "event/world/WeatherChangeEvent.h"
#include "event/world/WorldLoadEvent.h"
#include "event/world/WorldUnloadEvent.h"

#ifdef _WIN32
#pragma pop_macro("VOID")
#endif

namespace phpbridge {
namespace eventbridge {

namespace {

enum FieldKind {
    K_LONG,
    K_DOUBLE,
    K_STRING,
    K_BOOL,
    K_PLAYER,
    K_WORLD,
    K_ENTITY,
    K_ITEM,
    K_POSITION,
};

struct FieldDesc {
    const char* name;
    FieldKind kind;
};

struct EventEntry {
    const char* php;
    bool cancellable;
    const FieldDesc* fields;
    uint32_t fieldCount;
    void (*fill)(zval* fieldsArray, void* event);
    void (*cancel)(void* event, bool cancelled);
    bool (*isCancelled)(void* event);
    void (*install)(const EventEntry& entry);
};

// ---- field writers (the exported shape of every field kind) ----
void putLong(zval* arr, const char* key, int64_t value) {
    add_assoc_long(arr, key, (zend_long)value);
}
void putDouble(zval* arr, const char* key, double value) {
    add_assoc_double(arr, key, value);
}
void putBool(zval* arr, const char* key, bool value) {
    add_assoc_bool(arr, key, value ? 1 : 0);
}
void putString(zval* arr, const char* key, const std::string& value) {
    add_assoc_stringl(arr, key, value.data(), value.size());
}
void putPlayer(zval* arr, const char* key, cursestone::Player* player) {
    zval wrapper;
    api::makePlayerInto(&wrapper, player);
    add_assoc_zval(arr, key, &wrapper);
}
void putWorld(zval* arr, const char* key, cursestone::world::World* world) {
    zval wrapper;
    api::makeWorldInto(&wrapper, world);
    add_assoc_zval(arr, key, &wrapper);
}
void putEntity(zval* arr, const char* key, cursestone::entity::Entity* entity) {
    zval wrapper;
    api::makeEntityInto(&wrapper, entity);
    add_assoc_zval(arr, key, &wrapper);
}
void putItem(zval* arr, const char* key, const cursestone::item::ItemStack& item) {
    zval entry;
    array_init(&entry);
    add_assoc_long(&entry, "id", item.id);
    add_assoc_long(&entry, "meta", item.meta);
    add_assoc_long(&entry, "count", item.count);
    add_assoc_stringl(&entry, "nbt", item.nbt.data(), item.nbt.size());
    add_assoc_zval(arr, key, &entry);
}
void putPosition(zval* arr, const char* key, const cursestone::math::Vector3& pos) {
    zval entry;
    array_init(&entry);
    add_assoc_double(&entry, "x", pos.x);
    add_assoc_double(&entry, "y", pos.y);
    add_assoc_double(&entry, "z", pos.z);
    add_assoc_zval(arr, key, &entry);
}

// ---- per-event fill functions ----
static void fill_PlayerJoinEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerJoinEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putString(arr, "message", ev.message);
}

static void fill_PlayerQuitEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerQuitEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putString(arr, "message", ev.message);
}

static void fill_PlayerChatEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerChatEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putString(arr, "message", ev.message);
}

static void fill_PlayerDeathEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerDeathEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putString(arr, "message", ev.message);
}

static void fill_PlayerMoveEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerMoveEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putDouble(arr, "fromX", ev.fromX);
    putDouble(arr, "fromY", ev.fromY);
    putDouble(arr, "fromZ", ev.fromZ);
    putDouble(arr, "toX", ev.toX);
    putDouble(arr, "toY", ev.toY);
    putDouble(arr, "toZ", ev.toZ);
}

static void fill_PlayerTeleportEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerTeleportEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putDouble(arr, "fromX", ev.fromX);
    putDouble(arr, "fromY", ev.fromY);
    putDouble(arr, "fromZ", ev.fromZ);
    putDouble(arr, "toX", ev.toX);
    putDouble(arr, "toY", ev.toY);
    putDouble(arr, "toZ", ev.toZ);
}

static void fill_PlayerRespawnEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerRespawnEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putDouble(arr, "respawnX", ev.respawnX);
    putDouble(arr, "respawnY", ev.respawnY);
    putDouble(arr, "respawnZ", ev.respawnZ);
}

static void fill_PlayerInteractEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerInteractEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putLong(arr, "action", ev.action);
    putLong(arr, "blockX", ev.blockX);
    putLong(arr, "blockY", ev.blockY);
    putLong(arr, "blockZ", ev.blockZ);
    putLong(arr, "face", ev.face);
    putItem(arr, "item", ev.item);
}

static void fill_PlayerToggleSneakEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerToggleSneakEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putBool(arr, "sneaking", ev.isSneaking());
}

static void fill_PlayerToggleSprintEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerToggleSprintEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putBool(arr, "sprinting", ev.isSprinting());
}

static void fill_PlayerGamemodeChangeEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerGamemodeChangeEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putLong(arr, "oldGamemode", ev.getOldGamemode());
    putLong(arr, "newGamemode", ev.getNewGamemode());
}

static void fill_PlayerItemHeldEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerItemHeldEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putLong(arr, "slot", ev.slot);
    putLong(arr, "hotbarSlot", ev.hotbarSlot);
    putItem(arr, "item", ev.item);
}

static void fill_PlayerInteractEntityEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerInteractEntityEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putEntity(arr, "target", ev.target);
    putLong(arr, "targetEid", ev.targetEid);
    putLong(arr, "targetType", ev.targetType);
    putLong(arr, "action", ev.action);
}

static void fill_PlayerDropItemEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::player::PlayerDropItemEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putItem(arr, "item", ev.item);
}

static void fill_BlockBreakEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::block::BlockBreakEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putPosition(arr, "pos", ev.pos);
    putLong(arr, "blockId", ev.block_id);
}

static void fill_BlockPlaceEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::block::BlockPlaceEvent*>(raw);
    putPlayer(arr, "player", ev.player);
    putPosition(arr, "pos", ev.pos);
    putLong(arr, "blockId", ev.block_id);
}

static void fill_EntityDamageEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::entity::EntityDamageEvent*>(raw);
    putEntity(arr, "entity", ev.entity);
    putDouble(arr, "amount", ev.amount);
    putLong(arr, "cause", (int64_t)ev.cause);
    putLong(arr, "victimEid", ev.victimEid);
    putLong(arr, "victimType", ev.victimType);
}

static void fill_EntityDamageByEntityEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::entity::EntityDamageByEntityEvent*>(raw);
    putEntity(arr, "entity", ev.entity);
    putDouble(arr, "amount", ev.amount);
    putLong(arr, "cause", (int64_t)ev.cause);
    putLong(arr, "victimEid", ev.victimEid);
    putLong(arr, "victimType", ev.victimType);
    putEntity(arr, "damager", ev.damager);
}

static void fill_EntityDeathEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::entity::EntityDeathEvent*>(raw);
    putLong(arr, "victimEid", ev.victimEid);
    putLong(arr, "victimType", ev.victimType);
    putLong(arr, "cause", (int64_t)ev.cause);
    putEntity(arr, "damager", ev.damager);
}

static void fill_EntitySpawnEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::entity::EntitySpawnEvent*>(raw);
    putString(arr, "world", ev.world);
    putLong(arr, "type", ev.type);
    putDouble(arr, "x", ev.x);
    putDouble(arr, "y", ev.y);
    putDouble(arr, "z", ev.z);
    putString(arr, "source", ev.source);
}

static void fill_WeatherChangeEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::world::WeatherChangeEvent*>(raw);
    putWorld(arr, "world", ev.world);
    putLong(arr, "oldState", ev.oldState);
    putLong(arr, "newState", ev.newState);
}

static void fill_PluginEnableEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::plugin::PluginEnableEvent*>(raw);
    putString(arr, "name", ev.name);
    putString(arr, "version", ev.version);
}

static void fill_PluginDisableEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::plugin::PluginDisableEvent*>(raw);
    putString(arr, "name", ev.name);
}

static void fill_InventoryOpenEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::inventory::InventoryOpenEvent*>(raw);
    putPlayer(arr, "who", ev.who);
}

static void fill_InventoryCloseEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::inventory::InventoryCloseEvent*>(raw);
    putPlayer(arr, "who", ev.who);
}

static void fill_WorldLoadEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::world::WorldLoadEvent*>(raw);
    putWorld(arr, "world", ev.world);
}

static void fill_WorldUnloadEvent(zval* arr, void* raw) {
    auto& ev = *static_cast<cursestone::event::world::WorldUnloadEvent*>(raw);
    putWorld(arr, "world", ev.world);
}

// ---- field lists (the order matches the fill function above each one) ----
static const FieldDesc kPlayerMessageFields[] = {{"player", K_PLAYER}, {"message", K_STRING}};
static const FieldDesc kPlayerMoveFields[] = {{"player", K_PLAYER},  {"fromX", K_DOUBLE},
                                              {"fromY", K_DOUBLE},   {"fromZ", K_DOUBLE},
                                              {"toX", K_DOUBLE},     {"toY", K_DOUBLE},
                                              {"toZ", K_DOUBLE}};
static const FieldDesc kPlayerRespawnFields[] = {{"player", K_PLAYER}, {"respawnX", K_DOUBLE},
                                                 {"respawnY", K_DOUBLE},
                                                 {"respawnZ", K_DOUBLE}};
static const FieldDesc kPlayerInteractFields[] = {{"player", K_PLAYER}, {"action", K_LONG},
                                                  {"blockX", K_LONG},   {"blockY", K_LONG},
                                                  {"blockZ", K_LONG},   {"face", K_LONG},
                                                  {"item", K_ITEM}};
static const FieldDesc kPlayerStateToggleFields[] = {{"player", K_PLAYER}, {"state", K_BOOL}};
static const FieldDesc kPlayerGamemodeFields[] = {{"player", K_PLAYER},
                                                  {"oldGamemode", K_LONG},
                                                  {"newGamemode", K_LONG}};
static const FieldDesc kPlayerItemHeldFields[] = {{"player", K_PLAYER}, {"slot", K_LONG},
                                                  {"hotbarSlot", K_LONG}, {"item", K_ITEM}};
static const FieldDesc kPlayerInteractEntityFields[] = {{"player", K_PLAYER},
                                                        {"target", K_ENTITY},
                                                        {"targetEid", K_LONG},
                                                        {"targetType", K_LONG},
                                                        {"action", K_LONG}};
static const FieldDesc kPlayerItemFields[] = {{"player", K_PLAYER}, {"item", K_ITEM}};
static const FieldDesc kBlockFields[] = {{"player", K_PLAYER},
                                         {"pos", K_POSITION},
                                         {"blockId", K_LONG}};
static const FieldDesc kEntityDamageFields[] = {{"entity", K_ENTITY}, {"amount", K_DOUBLE},
                                                {"cause", K_LONG},    {"victimEid", K_LONG},
                                                {"victimType", K_LONG}};
static const FieldDesc kEntityDamageByEntityFields[] = {{"entity", K_ENTITY},
                                                        {"amount", K_DOUBLE},
                                                        {"cause", K_LONG},
                                                        {"victimEid", K_LONG},
                                                        {"victimType", K_LONG},
                                                        {"damager", K_ENTITY}};
static const FieldDesc kEntityDeathFields[] = {{"victimEid", K_LONG},
                                               {"victimType", K_LONG},
                                               {"cause", K_LONG},
                                               {"damager", K_ENTITY}};
static const FieldDesc kEntitySpawnFields[] = {{"world", K_STRING}, {"type", K_LONG},
                                               {"x", K_DOUBLE},     {"y", K_DOUBLE},
                                               {"z", K_DOUBLE},     {"source", K_STRING}};
static const FieldDesc kWorldField[] = {{"world", K_WORLD}};
static const FieldDesc kWeatherFields[] = {{"world", K_WORLD},
                                           {"oldState", K_LONG},
                                           {"newState", K_LONG}};
static const FieldDesc kPluginEnableFields[] = {{"name", K_STRING}, {"version", K_STRING}};
static const FieldDesc kPluginNameFields[] = {{"name", K_STRING}};
static const FieldDesc kInventoryWhoFields[] = {{"who", K_PLAYER}};

using cursestone::event::EventManager;
using cursestone::event::EventPriority;

// Defined below; installEntry only reads the table when the BIND entries
// instantiate it.
extern const EventEntry kEvents[];

// ---- listener state (fast path for events PHP never listens to) ----
std::set<std::string>& listenerSet() {
    static std::set<std::string> set;
    return set;
}

bool hasListener(const char* phpName) {
    return listenerSet().count(phpName) != 0;
}

void dispatchToPhp(const EventEntry& entry, void* event) {
    PhpRuntime& runtime = PhpRuntime::get();
    // Events with no PHP listeners skip the whole export path: PlayerMove
    // fires constantly and building wrappers for nothing would burn the
    // tick budget.
    if (!runtime.requestActive() || !hasListener(entry.php))
        return;

    zval fields;
    array_init(&fields);
    entry.fill(&fields, event);

    zval handle;
    api::EventHandleData data{event, entry.cancel, entry.isCancelled};
    api::makeEventHandleInto(&handle, data);

    zval params[3];
    ZVAL_STRING(&params[0], entry.php);
    ZVAL_COPY_VALUE(&params[1], &fields);
    ZVAL_COPY_VALUE(&params[2], &handle);
    runtime.callPhp("cursestone\\cursestone_dispatch_event", params, 3);
    zval_ptr_dtor(&params[0]);
    zval_ptr_dtor(&params[1]);
    zval_ptr_dtor(&params[2]);
}

template <typename E>
void installEntry(const EventEntry& entry) {
    // The static table address is an opaque owner tag; the listeners stay
    // installed for the process lifetime and no-op while no request is
    // active, so they survive request restarts and dlclose no-ops.
    EventManager::get().listen<E>(
        (void*)&kEvents, [entry](E& ev) { dispatchToPhp(entry, &ev); },
        EventPriority::NORMAL, false);
}

// Cancellation goes through a constrained overload set: only events that
// actually inherit Cancellable get real pointers, the rest get no-ops, so
// the BIND table never names a member a non-cancellable event lacks.
template <typename E>
concept CancellableEvent = requires(E e) {
    e.setCancelled(true);
    e.isCancelled();
};

template <typename E>
    requires CancellableEvent<E>
void cancelFn(void* event, bool cancelled) {
    static_cast<E*>(event)->setCancelled(cancelled);
}
template <typename E>
    requires(!CancellableEvent<E>)
void cancelFn(void*, bool) {}

template <typename E>
    requires CancellableEvent<E>
bool isCancelledFn(void* event) {
    return static_cast<E*>(event)->isCancelled();
}
template <typename E>
    requires(!CancellableEvent<E>)
bool isCancelledFn(void*) {
    return false;
}

#define BIND(EVENT_TYPE, PHP_NAME, CANC, FIELDS, FILL)                                             \
    {                                                                                              \
        PHP_NAME, CANC, FIELDS, (uint32_t)(sizeof(FIELDS) / sizeof(FIELDS[0])),                    \
            FILL,                                                                                  \
            cancelFn<EVENT_TYPE>,                                                                  \
            isCancelledFn<EVENT_TYPE>,                                                             \
            +[](const EventEntry& e) { installEntry<EVENT_TYPE>(e); }                              \
    }

// The table: one entry per bound event.
const EventEntry kEvents[] = {
    BIND(cursestone::event::player::PlayerJoinEvent, "PlayerJoinEvent", true, kPlayerMessageFields,
         fill_PlayerJoinEvent),
    BIND(cursestone::event::player::PlayerQuitEvent, "PlayerQuitEvent", true, kPlayerMessageFields,
         fill_PlayerQuitEvent),
    BIND(cursestone::event::player::PlayerChatEvent, "PlayerChatEvent", true, kPlayerMessageFields,
         fill_PlayerChatEvent),
    BIND(cursestone::event::player::PlayerDeathEvent, "PlayerDeathEvent", true,
         kPlayerMessageFields, fill_PlayerDeathEvent),
    BIND(cursestone::event::player::PlayerMoveEvent, "PlayerMoveEvent", true, kPlayerMoveFields,
         fill_PlayerMoveEvent),
    BIND(cursestone::event::player::PlayerTeleportEvent, "PlayerTeleportEvent", true,
         kPlayerMoveFields, fill_PlayerTeleportEvent),
    BIND(cursestone::event::player::PlayerRespawnEvent, "PlayerRespawnEvent", false,
         kPlayerRespawnFields, fill_PlayerRespawnEvent),
    BIND(cursestone::event::player::PlayerInteractEvent, "PlayerInteractEvent", true,
         kPlayerInteractFields, fill_PlayerInteractEvent),
    BIND(cursestone::event::player::PlayerToggleSneakEvent, "PlayerToggleSneakEvent", true,
         kPlayerStateToggleFields, fill_PlayerToggleSneakEvent),
    BIND(cursestone::event::player::PlayerToggleSprintEvent, "PlayerToggleSprintEvent", true,
         kPlayerStateToggleFields, fill_PlayerToggleSprintEvent),
    BIND(cursestone::event::player::PlayerGamemodeChangeEvent, "PlayerGamemodeChangeEvent", true,
         kPlayerGamemodeFields, fill_PlayerGamemodeChangeEvent),
    BIND(cursestone::event::player::PlayerItemHeldEvent, "PlayerItemHeldEvent", true,
         kPlayerItemHeldFields, fill_PlayerItemHeldEvent),
    BIND(cursestone::event::player::PlayerInteractEntityEvent, "PlayerInteractEntityEvent", true,
         kPlayerInteractEntityFields, fill_PlayerInteractEntityEvent),
    BIND(cursestone::event::player::PlayerDropItemEvent, "PlayerDropItemEvent", true,
         kPlayerItemFields, fill_PlayerDropItemEvent),
    BIND(cursestone::event::block::BlockBreakEvent, "BlockBreakEvent", true, kBlockFields,
         fill_BlockBreakEvent),
    BIND(cursestone::event::block::BlockPlaceEvent, "BlockPlaceEvent", true, kBlockFields,
         fill_BlockPlaceEvent),
    BIND(cursestone::event::entity::EntityDamageEvent, "EntityDamageEvent", true,
         kEntityDamageFields, fill_EntityDamageEvent),
    BIND(cursestone::event::entity::EntityDamageByEntityEvent, "EntityDamageByEntityEvent", true,
         kEntityDamageByEntityFields, fill_EntityDamageByEntityEvent),
    BIND(cursestone::event::entity::EntityDeathEvent, "EntityDeathEvent", false,
         kEntityDeathFields, fill_EntityDeathEvent),
    BIND(cursestone::event::entity::EntitySpawnEvent, "EntitySpawnEvent", true,
         kEntitySpawnFields, fill_EntitySpawnEvent),
    BIND(cursestone::event::world::WorldLoadEvent, "WorldLoadEvent", false, kWorldField,
         fill_WorldLoadEvent),
    BIND(cursestone::event::world::WorldUnloadEvent, "WorldUnloadEvent", false, kWorldField,
         fill_WorldUnloadEvent),
    BIND(cursestone::event::world::WeatherChangeEvent, "WeatherChangeEvent", true,
         kWeatherFields, fill_WeatherChangeEvent),
    BIND(cursestone::event::plugin::PluginEnableEvent, "PluginEnableEvent", false,
         kPluginEnableFields, fill_PluginEnableEvent),
    BIND(cursestone::event::plugin::PluginDisableEvent, "PluginDisableEvent", false,
         kPluginNameFields, fill_PluginDisableEvent),
    BIND(cursestone::event::inventory::InventoryOpenEvent, "InventoryOpenEvent", true,
         kInventoryWhoFields, fill_InventoryOpenEvent),
    BIND(cursestone::event::inventory::InventoryCloseEvent, "InventoryCloseEvent", false,
         kInventoryWhoFields, fill_InventoryCloseEvent),
};

} // namespace

void registerEventClasses(zend_class_entry* eventBase) {
    for (const EventEntry& entry : kEvents) {
        std::string name = std::string("cs\\event\\") + entry.php;
        zend_class_entry tmp;
        INIT_CLASS_ENTRY_EX(tmp, name.c_str(), name.size(), nullptr);
        zend_class_entry* ce = zend_register_internal_class_ex(&tmp, eventBase);
        for (uint32_t i = 0; i < entry.fieldCount; ++i)
            zend_declare_property_null(ce, entry.fields[i].name,
                                       strlen(entry.fields[i].name), ZEND_ACC_PUBLIC);
    }
}

void installListeners() {
    static bool installed = false;
    if (installed)
        return;
    installed = true;
    for (const EventEntry& entry : kEvents)
        entry.install(entry);
}

void markListener(const char* phpName) {
    listenerSet().insert(phpName);
}

void clearListeners() {
    listenerSet().clear();
}

} // namespace eventbridge
} // namespace phpbridge
