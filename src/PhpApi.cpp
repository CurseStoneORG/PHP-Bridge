#include "PhpApi.h"

#include "EventBridge.h"
#include "PhpRuntime.h"

#include <main/SAPI.h>
#include <Zend/zend_API.h>
#include <Zend/zend_exceptions.h>

#include <cmath>
#include <algorithm>

#include "cursestone/Config.h"
#include "cursestone/Logger.h"
#include "cursestone/Registries.h"
#include "cursestone/Server.h"

#include "command/Command.h"
#include "command/CommandSender.h"
#include "entity/Entity.h"
#include "item/ItemStack.h"
#include "Player.h"
#include "scheduler/CallbackTask.h"
#include "scheduler/ServerScheduler.h"
#include "world/World.h"

namespace phpbridge {
namespace api {

namespace {

// Internal objects carry one extra pointer slot. It sits BEFORE the
// zend_object: zend_object ends in a flexible properties table whose last
// slot is subtracted from the allocation (zend_object_properties_size), so
// anything stored after it would land outside the allocation and be
// overwritten by the next heap object.
struct NativeAny {
    void* ptr;
    zend_object std;
};

zend_object_handlers g_handlers;
zend_object_handlers g_eventHandleHandlers;
bool g_handlersInit = false;

zend_object* nativeCreate(zend_class_entry* ce) {
    auto* obj = static_cast<NativeAny*>(
        emalloc(sizeof(NativeAny) + zend_object_properties_size(ce)));
    obj->ptr = nullptr;
    zend_object_std_init(&obj->std, ce);
    object_properties_init(&obj->std, ce);
    obj->std.handlers = &g_handlers;
    return &obj->std;
}

void nativeFree(zend_object* object) {
    zend_object_std_dtor(object);
    efree(object);
}

void nativeFreeEventHandle(zend_object* object) {
    auto* obj = reinterpret_cast<NativeAny*>(reinterpret_cast<char*>(object) -
                                            offsetof(NativeAny, std));
    delete static_cast<EventHandleData*>(obj->ptr);
    zend_object_std_dtor(object);
    efree(object);
}

void initHandlers() {
    if (g_handlersInit)
        return;
    memcpy(&g_handlers, zend_get_std_object_handlers(), sizeof(zend_object_handlers));
    g_handlers.free_obj = nativeFree;
    memcpy(&g_eventHandleHandlers, &g_handlers, sizeof(zend_object_handlers));
    g_eventHandleHandlers.free_obj = nativeFreeEventHandle;
    g_handlersInit = true;
}

template <typename T>
T* nativePtr(zval* object) {
    if (!object || Z_TYPE_P(object) != IS_OBJECT)
        return nullptr;
    auto* holder = reinterpret_cast<NativeAny*>(reinterpret_cast<char*>(Z_OBJ_P(object)) -
                                                offsetof(NativeAny, std));
    return static_cast<T*>(holder->ptr);
}

zend_class_entry* ce_server = nullptr;
zend_class_entry* ce_player = nullptr;
zend_class_entry* ce_world = nullptr;
zend_class_entry* ce_entity = nullptr;
zend_class_entry* ce_logger = nullptr;
zend_class_entry* ce_config = nullptr;
zend_class_entry* ce_sender = nullptr;
zend_class_entry* ce_scheduler = nullptr;
zend_class_entry* ce_event_handle = nullptr;
zend_class_entry* ce_bridge = nullptr;
zend_class_entry* ce_event_base = nullptr;

// Runs inside PHP_METHOD bodies only: getThis() expands EX(execute_data),
// which only exists in the engine's function frame.
#define NATIVE_THIS_PTR()                                                                          \
    (reinterpret_cast<NativeAny*>(reinterpret_cast<char*>(Z_OBJ_P(getThis())) -                    \
                                   offsetof(NativeAny, std))                                       \
         ->ptr)

// ---- arginfo (untyped on purpose: the stub carries the typed API) ----
#define ARG0(name)                                                                                 \
    ZEND_BEGIN_ARG_INFO_EX(arginfo_##name, 0, 0, 0)                                                \
    ZEND_END_ARG_INFO()
#define ARG1(name)                                                                                 \
    ZEND_BEGIN_ARG_INFO_EX(arginfo_##name, 0, 0, 1)                                                \
    ZEND_END_ARG_INFO()
#define ARG2(name)                                                                                 \
    ZEND_BEGIN_ARG_INFO_EX(arginfo_##name, 0, 0, 2)                                                \
    ZEND_END_ARG_INFO()
#define ARG3(name)                                                                                 \
    ZEND_BEGIN_ARG_INFO_EX(arginfo_##name, 0, 0, 3)                                                \
    ZEND_END_ARG_INFO()
#define ARG4(name)                                                                                 \
    ZEND_BEGIN_ARG_INFO_EX(arginfo_##name, 0, 0, 4)                                                \
    ZEND_END_ARG_INFO()

ARG0(server_getMotd)
ARG0(server_getMaxPlayers)
ARG0(server_getTps)
ARG0(server_getMspt)
ARG0(server_getCurrentTick)
ARG0(server_getDefaultWorld)
ARG0(server_getWorlds)
ARG0(server_getOnlinePlayers)
ARG0(server_getScheduler)
ARG1(server_broadcast)
ARG1(server_dispatchCommand)
ARG1(server_getPlayer)
ARG1(server_getWorld)
ARG1(server_unloadWorld)
ARG3(server_loadWorld)

ARG0(player_getName)
ARG0(player_getDisplayName)
ARG0(player_isOnline)
ARG0(player_isOp)
ARG0(player_isSneaking)
ARG0(player_getHealth)
ARG0(player_getMaxHealth)
ARG0(player_getGamemode)
ARG0(player_getWorld)
ARG0(player_getPosition)
ARG0(player_getYaw)
ARG0(player_getPitch)
ARG1(player_sendMessage)
ARG1(player_setOp)
ARG1(player_hasPermission)
ARG1(player_setHealth)
ARG1(player_setGamemode)
ARG1(player_kick)
ARG3(player_teleport)

ARG0(world_getName)
ARG0(world_getSeed)
ARG0(world_getTime)
ARG0(world_isRaining)
ARG0(world_isThundering)
ARG0(world_getDimension)
ARG0(world_getSpawn)
ARG0(world_isChunkLoaded)
ARG1(world_setTime)
ARG1(world_setWeather)
ARG3(world_getBlockId)
ARG3(world_getBlockData)
ARG3(world_setSpawn)

ARG1(logger_info)
ARG1(logger_warn)
ARG1(logger_error)
ARG1(logger_debug)

ARG1(config_get)
ARG2(config_getInt)
ARG2(config_getBool)
ARG2(config_getFloat)
ARG2(config_set)
ARG2(config_setInt)
ARG2(config_setBool)
ARG2(config_setFloat)

ARG0(entity_getRuntimeId)
ARG0(entity_getPosition)
ARG0(entity_getYaw)
ARG0(entity_getPitch)
ARG0(entity_isPlayer)
ARG1(config_has)
ARG1(config_remove)
ARG0(config_save)
ARG0(config_reload)

ARG0(sender_getName)
ARG0(sender_isOp)
ARG0(sender_isPlayer)
ARG1(sender_sendMessage)
ARG1(sender_hasPermission)

ARG2(scheduler_scheduleDelayedTask)
ARG2(scheduler_scheduleRepeatingTask)
ARG3(scheduler_scheduleDelayedRepeatingTask)
ARG2(scheduler_cancelTask)

ARG0(eventhandle_cancel)
ARG0(eventhandle_isCancelled)

ARG0(eventbase_cancel)
ARG0(eventbase_isCancelled)

ARG1(bridge_log)
ARG1(bridge_dataFolder)
ARG1(bridge_pluginLogger)
ARG1(bridge_pluginConfig)
ARG1(bridge_releasePlugin)
ARG4(bridge_registerCommand)
ARG1(bridge_markListener)
ARG4(bridge_scheduleTask)
ARG2(bridge_cancelTask)

// ---- helpers ----
void retPlayer(zval* return_value, cursestone::Player* player) {
    if (!player) {
        RETURN_NULL();
    }
    zval wrapper;
    makePlayerInto(&wrapper, player);
    RETURN_ZVAL(&wrapper, 1, 1);
}

void retWorld(zval* return_value, cursestone::world::World* world) {
    if (!world) {
        RETURN_NULL();
    }
    zval wrapper;
    makeWorldInto(&wrapper, world);
    RETURN_ZVAL(&wrapper, 1, 1);
}

void retPosition(zval* return_value, double x, double y, double z) {
    array_init(return_value);
    add_assoc_double(return_value, "x", x);
    add_assoc_double(return_value, "y", y);
    add_assoc_double(return_value, "z", z);
}

// Invokes a stored PHP callable in-request; exceptions and bailouts are
// logged, never propagated into the server.
bool callStored(zval* callable, zval* params, uint32_t argc, zval* retval) {
    bool ok = false;
    zend_try {
        if (call_user_function(nullptr, nullptr, callable, retval, argc, params) == SUCCESS)
            ok = true;
    }
    zend_end_try();
    if (EG(exception)) {
        PhpRuntime::get().logCaughtException("PHP callback");
        ok = false;
    }
    return ok;
}

// Drops a C++-owned callable zval. After a request shutdown the engine's
// allocator is gone, so the free is skipped then (at process exit the OS
// reclaims; at reload the callable belongs to a request already ended).
void releaseStored(zval* callable) {
    if (PhpRuntime::get().requestActive())
        zval_ptr_dtor(callable);
}

// Native command whose execute() forwards into a PHP callable.
class PhpCommand : public cursestone::Command {
  public:
    PhpCommand(std::string name, std::string description, std::string permission, void* ownerTag)
        : Command(std::move(name), std::move(description), "", std::move(permission)),
          ownerTag_(ownerTag) {}

    void setCallable(zval callable) {
        ZVAL_COPY(&callable_, &callable);
    }

    ~PhpCommand() override {
        releaseStored(&callable_);
    }

    bool execute(cursestone::CommandSender* sender, const std::string& label,
                 const std::vector<std::string>& args) override {
        if (!PhpRuntime::get().requestActive())
            return true;
        zval params[3];
        makeSenderInto(&params[0], sender);
        ZVAL_STRINGL(&params[1], label.data(), label.size());
        array_init_size(&params[2], (uint32_t)args.size());
        for (const std::string& arg : args)
            add_next_index_stringl(&params[2], arg.data(), arg.size());
        zval retval;
        bool ok = callStored(&callable_, params, 3, &retval);
        zval_ptr_dtor(&params[0]);
        zval_ptr_dtor(&params[1]);
        zval_ptr_dtor(&params[2]);
        if (ok)
            zval_ptr_dtor(&retval);
        return true;
    }

    // The per-plugin record pointer; SimpleCommandMap::unregisterByOwner
    // walks this tag when a PHP plugin releases.
    void* owner() const override {
        return ownerTag_;
    }

  private:
    void* ownerTag_;
    zval callable_{};
};

// ---- cs\Server ----
PHP_METHOD(Server, getMotd) {
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    if (!server)
        RETURN_EMPTY_STRING();
    std::string value = server->getMotd();
    RETURN_STRINGL(value.data(), value.size());
}

PHP_METHOD(Server, getMaxPlayers) {
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    RETURN_LONG(server ? server->getMaxPlayers() : 0);
}

PHP_METHOD(Server, getTps) {
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    RETURN_LONG(server ? server->getTps() : 0);
}

PHP_METHOD(Server, getMspt) {
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    RETURN_DOUBLE(server ? server->getMspt() : 0.0);
}

PHP_METHOD(Server, getCurrentTick) {
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    RETURN_LONG(server ? (zend_long)server->getCurrentTick() : 0);
}

PHP_METHOD(Server, broadcast) {
    char* msg;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(msg, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    if (server)
        server->broadcast(std::string(msg, len));
}

PHP_METHOD(Server, dispatchCommand) {
    char* line;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(line, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    if (!server)
        RETURN_FALSE;
    RETURN_BOOL(server->dispatchCommand(std::string(line, len)));
}

PHP_METHOD(Server, getPlayer) {
    char* name;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(name, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    if (!server)
        RETURN_NULL();
    retPlayer(return_value, server->getPlayer(std::string(name, len)));
}

PHP_METHOD(Server, getOnlinePlayers) {
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    array_init(return_value);
    if (!server)
        return;
    for (cursestone::Player* player : server->getOnlinePlayers()) {
        zval wrapper;
        makePlayerInto(&wrapper, player);
        zend_hash_next_index_insert(Z_ARRVAL_P(return_value), &wrapper);
    }
}

PHP_METHOD(Server, getWorld) {
    char* name;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(name, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    if (!server)
        RETURN_NULL();
    retWorld(return_value, server->getWorld(std::string(name, len)));
}

PHP_METHOD(Server, getDefaultWorld) {
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    if (!server)
        RETURN_NULL();
    retWorld(return_value, server->getDefaultWorld());
}

PHP_METHOD(Server, getWorlds) {
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    array_init(return_value);
    if (!server)
        return;
    for (cursestone::world::World* world : server->getWorlds()) {
        zval wrapper;
        makeWorldInto(&wrapper, world);
        zend_hash_next_index_insert(Z_ARRVAL_P(return_value), &wrapper);
    }
}

PHP_METHOD(Server, loadWorld) {
    char* name;
    size_t nameLen;
    char* generator;
    size_t genLen;
    zend_long seed = 0;
    ZEND_PARSE_PARAMETERS_START(2, 3)
    Z_PARAM_STRING(name, nameLen)
    Z_PARAM_STRING(generator, genLen)
    Z_PARAM_OPTIONAL
    Z_PARAM_LONG(seed)
    ZEND_PARSE_PARAMETERS_END();
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    if (!server)
        RETURN_NULL();
    retWorld(return_value, server->loadWorld(std::string(name, nameLen),
                                             std::string(generator, genLen), (long long)seed));
}

PHP_METHOD(Server, unloadWorld) {
    char* name;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(name, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    if (!server)
        RETURN_FALSE;
    RETURN_BOOL(server->unloadWorld(std::string(name, len)));
}

PHP_METHOD(Server, getScheduler) {
    auto* server = static_cast<cs::Server*>(NATIVE_THIS_PTR());
    if (!server || !server->getScheduler())
        RETURN_NULL();
    zval wrapper;
    makeSchedulerInto(&wrapper, server->getScheduler());
    RETURN_ZVAL(&wrapper, 1, 1);
}

// ---- cs\Player ----
PHP_METHOD(Player, getName) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    if (!player)
        RETURN_EMPTY_STRING();
    RETURN_STRINGL(player->getName().data(), player->getName().size());
}

PHP_METHOD(Player, getDisplayName) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    if (!player)
        RETURN_EMPTY_STRING();
    RETURN_STRINGL(player->getDisplayName().data(), player->getDisplayName().size());
}

PHP_METHOD(Player, isOnline) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    RETURN_BOOL(player && player->isOnline());
}

PHP_METHOD(Player, isOp) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    RETURN_BOOL(player && player->isOp());
}

PHP_METHOD(Player, setOp) {
    bool value;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_BOOL(value)
    ZEND_PARSE_PARAMETERS_END();
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    if (player)
        player->setOp(value);
}

PHP_METHOD(Player, isSneaking) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    RETURN_BOOL(player && player->isSneaking());
}

PHP_METHOD(Player, hasPermission) {
    char* node;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(node, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    RETURN_BOOL(player && player->hasPermission(std::string(node, len)));
}

PHP_METHOD(Player, getHealth) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    RETURN_DOUBLE(player ? player->health() : 0.0);
}

PHP_METHOD(Player, setHealth) {
    double value;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_DOUBLE(value)
    ZEND_PARSE_PARAMETERS_END();
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    // Player::setHealth(int) hides Living::setHealth(float); the server
    // side syncs health as an integer.
    if (player)
        player->setHealth((int)std::llround(value));
}

PHP_METHOD(Player, getMaxHealth) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    RETURN_DOUBLE(player ? player->maxHealth() : 0.0);
}

PHP_METHOD(Player, getGamemode) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    RETURN_LONG(player ? player->gamemode() : 0);
}

PHP_METHOD(Player, setGamemode) {
    zend_long gm;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_LONG(gm)
    ZEND_PARSE_PARAMETERS_END();
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    if (player)
        player->setGamemode((int)gm);
}

PHP_METHOD(Player, kick) {
    char* reason = nullptr;
    size_t len = 0;
    ZEND_PARSE_PARAMETERS_START(0, 1)
    Z_PARAM_OPTIONAL
    Z_PARAM_STRING(reason, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    if (player)
        player->kick(reason ? std::string(reason, len) : std::string("disconnect.kicked"));
}

PHP_METHOD(Player, sendMessage) {
    char* msg;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(msg, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    if (player)
        player->sendMessage(std::string(msg, len));
}

PHP_METHOD(Player, teleport) {
    double x, y, z;
    ZEND_PARSE_PARAMETERS_START(3, 3)
    Z_PARAM_DOUBLE(x)
    Z_PARAM_DOUBLE(y)
    Z_PARAM_DOUBLE(z)
    ZEND_PARSE_PARAMETERS_END();
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    if (player)
        player->teleport(x, y, z);
}

PHP_METHOD(Player, getWorld) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    retWorld(return_value, player ? player->getWorld() : nullptr);
}

PHP_METHOD(Player, getPosition) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    if (!player) {
        retPosition(return_value, 0, 0, 0);
        return;
    }
    const auto& pos = player->position();
    retPosition(return_value, pos.x, pos.y, pos.z);
}

PHP_METHOD(Player, getYaw) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    RETURN_DOUBLE(player ? player->yaw() : 0.0);
}

PHP_METHOD(Player, getPitch) {
    auto* player = static_cast<cursestone::Player*>(NATIVE_THIS_PTR());
    RETURN_DOUBLE(player ? player->pitch() : 0.0);
}

// ---- cs\World ----
PHP_METHOD(World, getName) {
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    if (!world)
        RETURN_EMPTY_STRING();
    RETURN_STRINGL(world->name().data(), world->name().size());
}

PHP_METHOD(World, getSeed) {
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    RETURN_LONG(world ? world->seed() : 0);
}

PHP_METHOD(World, getTime) {
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    RETURN_LONG(world ? world->time() : 0);
}

PHP_METHOD(World, setTime) {
    zend_long t;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_LONG(t)
    ZEND_PARSE_PARAMETERS_END();
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    if (world)
        world->setTime((int32_t)t);
}

PHP_METHOD(World, getBlockId) {
    zend_long x, y, z;
    ZEND_PARSE_PARAMETERS_START(3, 3)
    Z_PARAM_LONG(x)
    Z_PARAM_LONG(y)
    Z_PARAM_LONG(z)
    ZEND_PARSE_PARAMETERS_END();
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    RETURN_LONG(world ? world->getBlockId((int32_t)x, (int32_t)y, (int32_t)z) : 0);
}

PHP_METHOD(World, getBlockData) {
    zend_long x, y, z;
    ZEND_PARSE_PARAMETERS_START(3, 3)
    Z_PARAM_LONG(x)
    Z_PARAM_LONG(y)
    Z_PARAM_LONG(z)
    ZEND_PARSE_PARAMETERS_END();
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    RETURN_LONG(world ? world->getBlockData((int32_t)x, (int32_t)y, (int32_t)z) : 0);
}

PHP_METHOD(World, isRaining) {
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    RETURN_BOOL(world && world->isRaining());
}

PHP_METHOD(World, isThundering) {
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    RETURN_BOOL(world && world->isThundering());
}

PHP_METHOD(World, setWeather) {
    zend_long state, duration = 0;
    ZEND_PARSE_PARAMETERS_START(1, 2)
    Z_PARAM_LONG(state)
    Z_PARAM_OPTIONAL
    Z_PARAM_LONG(duration)
    ZEND_PARSE_PARAMETERS_END();
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    if (world)
        world->setWeather((int)state, (int32_t)duration);
}

PHP_METHOD(World, getDimension) {
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    RETURN_LONG(world ? world->dimension() : 0);
}

PHP_METHOD(World, getSpawn) {
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    if (!world) {
        retPosition(return_value, 0, 0, 0);
        return;
    }
    auto spawn = world->spawn();
    retPosition(return_value, spawn.x, spawn.y, spawn.z);
}

PHP_METHOD(World, setSpawn) {
    double x, y, z;
    ZEND_PARSE_PARAMETERS_START(3, 3)
    Z_PARAM_DOUBLE(x)
    Z_PARAM_DOUBLE(y)
    Z_PARAM_DOUBLE(z)
    ZEND_PARSE_PARAMETERS_END();
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    if (world)
        world->setSpawn({x, y, z});
}

PHP_METHOD(World, isChunkLoaded) {
    zend_long cx, cz;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_LONG(cx)
    Z_PARAM_LONG(cz)
    ZEND_PARSE_PARAMETERS_END();
    auto* world = static_cast<cursestone::world::World*>(NATIVE_THIS_PTR());
    RETURN_BOOL(world && world->isChunkLoaded((int32_t)cx, (int32_t)cz));
}

// ---- cs\Entity ----
PHP_METHOD(Entity, getRuntimeId) {
    auto* entity = static_cast<cursestone::entity::Entity*>(NATIVE_THIS_PTR());
    RETURN_LONG(entity ? entity->runtimeId() : 0);
}

PHP_METHOD(Entity, getPosition) {
    auto* entity = static_cast<cursestone::entity::Entity*>(NATIVE_THIS_PTR());
    if (!entity) {
        retPosition(return_value, 0, 0, 0);
        return;
    }
    const auto& pos = entity->position();
    retPosition(return_value, pos.x, pos.y, pos.z);
}

PHP_METHOD(Entity, getYaw) {
    auto* entity = static_cast<cursestone::entity::Entity*>(NATIVE_THIS_PTR());
    RETURN_DOUBLE(entity ? entity->yaw() : 0.0);
}

PHP_METHOD(Entity, getPitch) {
    auto* entity = static_cast<cursestone::entity::Entity*>(NATIVE_THIS_PTR());
    RETURN_DOUBLE(entity ? entity->pitch() : 0.0);
}

PHP_METHOD(Entity, isPlayer) {
    auto* entity = static_cast<cursestone::entity::Entity*>(NATIVE_THIS_PTR());
    RETURN_BOOL(entity && dynamic_cast<cursestone::Player*>(entity) != nullptr);
}

// ---- cs\Logger ----
#define LOGGER_METHOD(NAME, LEVEL)                                                                 \
    PHP_METHOD(Logger, NAME) {                                                                     \
        char* msg;                                                                                 \
        size_t len;                                                                                \
        ZEND_PARSE_PARAMETERS_START(1, 1)                                                          \
        Z_PARAM_STRING(msg, len)                                                                   \
        ZEND_PARSE_PARAMETERS_END();                                                               \
        auto* logger = static_cast<cs::Logger*>(NATIVE_THIS_PTR());                                    \
        if (logger)                                                                                \
            logger->LEVEL("%.*s", (int)len, msg);                                                  \
    }

LOGGER_METHOD(info, info)
LOGGER_METHOD(warn, warn)
LOGGER_METHOD(error, error)
LOGGER_METHOD(debug, debug)

// ---- cs\Config ----
PHP_METHOD(Config, get) {
    char* key;
    size_t keyLen;
    char* def = nullptr;
    size_t defLen = 0;
    ZEND_PARSE_PARAMETERS_START(1, 2)
    Z_PARAM_STRING(key, keyLen)
    Z_PARAM_OPTIONAL
    Z_PARAM_STRING_OR_NULL(def, defLen)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    if (!config)
        RETURN_EMPTY_STRING();
    std::string value = config->get(std::string(key, keyLen),
                                    def ? std::string(def, defLen) : std::string());
    RETURN_STRINGL(value.data(), value.size());
}

PHP_METHOD(Config, getInt) {
    char* key;
    size_t keyLen;
    zend_long def = 0;
    ZEND_PARSE_PARAMETERS_START(1, 2)
    Z_PARAM_STRING(key, keyLen)
    Z_PARAM_OPTIONAL
    Z_PARAM_LONG(def)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    RETURN_LONG(config ? config->getInt(std::string(key, keyLen), (int)def) : def);
}

PHP_METHOD(Config, getBool) {
    char* key;
    size_t keyLen;
    bool def = false;
    ZEND_PARSE_PARAMETERS_START(1, 2)
    Z_PARAM_STRING(key, keyLen)
    Z_PARAM_OPTIONAL
    Z_PARAM_BOOL(def)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    RETURN_BOOL(config ? config->getBool(std::string(key, keyLen), def) : def);
}

// cs::Config spells the floating accessors getDouble/setDouble.
PHP_METHOD(Config, getFloat) {
    char* key;
    size_t keyLen;
    double def = 0;
    ZEND_PARSE_PARAMETERS_START(1, 2)
    Z_PARAM_STRING(key, keyLen)
    Z_PARAM_OPTIONAL
    Z_PARAM_DOUBLE(def)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    RETURN_DOUBLE(config ? config->getDouble(std::string(key, keyLen), def) : def);
}

PHP_METHOD(Config, setInt) {
    char* key;
    size_t keyLen;
    zend_long value;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_STRING(key, keyLen)
    Z_PARAM_LONG(value)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    if (config)
        config->setInt(std::string(key, keyLen), (int)value);
}

PHP_METHOD(Config, setBool) {
    char* key;
    size_t keyLen;
    bool value;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_STRING(key, keyLen)
    Z_PARAM_BOOL(value)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    if (config)
        config->setBool(std::string(key, keyLen), value);
}

PHP_METHOD(Config, setFloat) {
    char* key;
    size_t keyLen;
    double value;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_STRING(key, keyLen)
    Z_PARAM_DOUBLE(value)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    if (config)
        config->setDouble(std::string(key, keyLen), value);
}

PHP_METHOD(Config, set) {
    char* key;
    size_t keyLen;
    char* value;
    size_t valueLen;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_STRING(key, keyLen)
    Z_PARAM_STRING(value, valueLen)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    if (config)
        config->set(std::string(key, keyLen), std::string(value, valueLen));
}

PHP_METHOD(Config, has) {
    char* key;
    size_t keyLen;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(key, keyLen)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    RETURN_BOOL(config && config->has(std::string(key, keyLen)));
}

PHP_METHOD(Config, remove) {
    char* key;
    size_t keyLen;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(key, keyLen)
    ZEND_PARSE_PARAMETERS_END();
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    if (config)
        config->remove(std::string(key, keyLen));
}

PHP_METHOD(Config, save) {
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    RETURN_BOOL(config && config->save());
}

PHP_METHOD(Config, reload) {
    auto* config = static_cast<cs::Config*>(NATIVE_THIS_PTR());
    RETURN_BOOL(config && config->reload());
}

// ---- cs\CommandSender ----
PHP_METHOD(CommandSender, getName) {
    auto* sender = static_cast<cursestone::CommandSender*>(NATIVE_THIS_PTR());
    if (!sender)
        RETURN_EMPTY_STRING();
    std::string name = sender->getName();
    RETURN_STRINGL(name.data(), name.size());
}

PHP_METHOD(CommandSender, isOp) {
    auto* sender = static_cast<cursestone::CommandSender*>(NATIVE_THIS_PTR());
    RETURN_BOOL(sender && sender->isOp());
}

PHP_METHOD(CommandSender, isPlayer) {
    auto* sender = static_cast<cursestone::CommandSender*>(NATIVE_THIS_PTR());
    RETURN_BOOL(sender && dynamic_cast<cursestone::Player*>(sender) != nullptr);
}

PHP_METHOD(CommandSender, sendMessage) {
    char* msg;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(msg, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* sender = static_cast<cursestone::CommandSender*>(NATIVE_THIS_PTR());
    if (sender)
        sender->sendMessage(std::string(msg, len));
}

PHP_METHOD(CommandSender, hasPermission) {
    char* node;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(node, len)
    ZEND_PARSE_PARAMETERS_END();
    auto* sender = static_cast<cursestone::CommandSender*>(NATIVE_THIS_PTR());
    RETURN_BOOL(sender && sender->hasPermission(std::string(node, len)));
}

// ---- cs\Scheduler ----
// Every method carries the plugin name: tasks are native objects holding a
// PHP callable, and the only reliable cleanup point is the plugin record.
zend_long scheduleForPlugin(zval* callable, int delay, int period, const char* plugin,
                            size_t pluginLen) {
    PhpRuntime& runtime = PhpRuntime::get();
    PhpPluginRecord* rec = runtime.record(std::string(plugin, pluginLen));
    cursestone::scheduler::ServerScheduler* scheduler =
        runtime.server() ? runtime.server()->getScheduler() : nullptr;
    if (!rec || !scheduler) {
        releaseStored(callable);
        return 0;
    }
    // The lambda copies and the shared_ptr deleter share ownership of the
    // callable; the deleter frees it exactly once, request permitting.
    auto* holder = new zval;
    ZVAL_COPY(holder, callable);
    std::shared_ptr<zval> guard(holder, [](zval* z) {
        releaseStored(z);
        delete z;
    });
    auto task = std::make_shared<cursestone::scheduler::CallbackTask>([guard]() {
        if (!PhpRuntime::get().requestActive())
            return;
        zval retval;
        if (callStored(guard.get(), nullptr, 0, &retval))
            zval_ptr_dtor(&retval);
    });
    uint64_t id = scheduler->scheduleSync(task, delay, period);
    rec->taskIds.push_back(id);
    return (zend_long)id;
}

PHP_METHOD(Scheduler, scheduleDelayedTask) {
    zval* callable;
    zend_long ticks;
    char* plugin;
    size_t pluginLen;
    ZEND_PARSE_PARAMETERS_START(3, 3)
    Z_PARAM_ZVAL(callable)
    Z_PARAM_LONG(ticks)
    Z_PARAM_STRING(plugin, pluginLen)
    ZEND_PARSE_PARAMETERS_END();
    if (!zend_is_callable(callable, 0, nullptr)) {
        zend_argument_type_error(1, "must be a valid callable");
        return;
    }
    RETURN_LONG(scheduleForPlugin(callable, (int)ticks, 0, plugin, pluginLen));
}

PHP_METHOD(Scheduler, scheduleRepeatingTask) {
    zval* callable;
    zend_long period;
    char* plugin;
    size_t pluginLen;
    ZEND_PARSE_PARAMETERS_START(3, 3)
    Z_PARAM_ZVAL(callable)
    Z_PARAM_LONG(period)
    Z_PARAM_STRING(plugin, pluginLen)
    ZEND_PARSE_PARAMETERS_END();
    if (!zend_is_callable(callable, 0, nullptr)) {
        zend_argument_type_error(1, "must be a valid callable");
        return;
    }
    RETURN_LONG(scheduleForPlugin(callable, (int)period, (int)period, plugin, pluginLen));
}

PHP_METHOD(Scheduler, scheduleDelayedRepeatingTask) {
    zval* callable;
    zend_long delay, period;
    char* plugin;
    size_t pluginLen;
    ZEND_PARSE_PARAMETERS_START(4, 4)
    Z_PARAM_ZVAL(callable)
    Z_PARAM_LONG(delay)
    Z_PARAM_LONG(period)
    Z_PARAM_STRING(plugin, pluginLen)
    ZEND_PARSE_PARAMETERS_END();
    if (!zend_is_callable(callable, 0, nullptr)) {
        zend_argument_type_error(1, "must be a valid callable");
        return;
    }
    RETURN_LONG(scheduleForPlugin(callable, (int)delay, (int)period, plugin, pluginLen));
}

PHP_METHOD(Scheduler, cancelTask) {
    zend_long id;
    char* plugin;
    size_t pluginLen;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_LONG(id)
    Z_PARAM_STRING(plugin, pluginLen)
    ZEND_PARSE_PARAMETERS_END();
    PhpRuntime& runtime = PhpRuntime::get();
    PhpPluginRecord* rec = runtime.record(std::string(plugin, pluginLen));
    cursestone::scheduler::ServerScheduler* scheduler =
        runtime.server() ? runtime.server()->getScheduler() : nullptr;
    if (!rec || !scheduler) {
        RETURN_FALSE;
    }
    bool cancelled = scheduler->cancel((uint64_t)id);
    auto& ids = rec->taskIds;
    ids.erase(std::remove(ids.begin(), ids.end(), (uint64_t)id), ids.end());
    RETURN_BOOL(cancelled);
}

// ---- cs\EventHandle ----
PHP_METHOD(EventHandle, cancel) {
    auto* data = static_cast<EventHandleData*>(NATIVE_THIS_PTR());
    if (data && data->setCancelled)
        data->setCancelled(data->event, true);
}

PHP_METHOD(EventHandle, isCancelled) {
    auto* data = static_cast<EventHandleData*>(NATIVE_THIS_PTR());
    RETURN_BOOL(data && data->isCancelled && data->isCancelled(data->event));
}

// ---- cs\event\Event (base) ----
PHP_METHOD(Event, cancel) {
    zval rv;
    zval* handle = zend_read_property(nullptr, Z_OBJ_P(getThis()), ZEND_STRL("handle"), true, &rv);
    auto* data = static_cast<EventHandleData*>(nativePtr<EventHandleData>(handle));
    if (data && data->setCancelled)
        data->setCancelled(data->event, true);
}

PHP_METHOD(Event, isCancelled) {
    zval rv;
    zval* handle = zend_read_property(nullptr, Z_OBJ_P(getThis()), ZEND_STRL("handle"), true, &rv);
    auto* data = static_cast<EventHandleData*>(nativePtr<EventHandleData>(handle));
    RETURN_BOOL(data && data->isCancelled && data->isCancelled(data->event));
}

// ---- cs\Bridge (the @internal PHP-to-C++ glue) ----
PHP_METHOD(Bridge, log) {
    char* msg;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(msg, len)
    ZEND_PARSE_PARAMETERS_END();
    cs::Logger* log = PhpRuntime::get().log();
    if (log)
        log->info("%.*s", (int)len, msg);
}

PHP_METHOD(Bridge, dataFolder) {
    char* name;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(name, len)
    ZEND_PARSE_PARAMETERS_END();
    PhpPluginRecord* rec = PhpRuntime::get().record(std::string(name, len));
    if (!rec)
        RETURN_EMPTY_STRING();
    RETURN_STRINGL(rec->dataFolder.data(), rec->dataFolder.size());
}

PHP_METHOD(Bridge, pluginLogger) {
    char* name;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(name, len)
    ZEND_PARSE_PARAMETERS_END();
    PhpPluginRecord* rec = PhpRuntime::get().record(std::string(name, len));
    if (!rec || !rec->logger)
        RETURN_NULL();
    zval wrapper;
    makeLoggerInto(&wrapper, rec->logger.get());
    RETURN_ZVAL(&wrapper, 1, 1);
}

PHP_METHOD(Bridge, pluginConfig) {
    char* name;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(name, len)
    ZEND_PARSE_PARAMETERS_END();
    PhpPluginRecord* rec = PhpRuntime::get().record(std::string(name, len));
    if (!rec)
        RETURN_NULL();
    zval wrapper;
    makeConfigInto(&wrapper, PhpRuntime::get().recordConfig(*rec));
    RETURN_ZVAL(&wrapper, 1, 1);
}

PHP_METHOD(Bridge, releasePlugin) {
    char* name;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(name, len)
    ZEND_PARSE_PARAMETERS_END();
    PhpRuntime::get().releaseRecord(std::string(name, len));
}

PHP_METHOD(Bridge, markListener) {
    char* name;
    size_t len;
    ZEND_PARSE_PARAMETERS_START(1, 1)
    Z_PARAM_STRING(name, len)
    ZEND_PARSE_PARAMETERS_END();
    eventbridge::markListener(std::string(name, len).c_str());
}

PHP_METHOD(Bridge, scheduleTask) {
    char* plugin;
    size_t pluginLen;
    zval* callable;
    zend_long delay, period;
    ZEND_PARSE_PARAMETERS_START(4, 4)
    Z_PARAM_STRING(plugin, pluginLen)
    Z_PARAM_ZVAL(callable)
    Z_PARAM_LONG(delay)
    Z_PARAM_LONG(period)
    ZEND_PARSE_PARAMETERS_END();
    if (!zend_is_callable(callable, 0, nullptr)) {
        zend_argument_type_error(2, "must be a valid callable");
        return;
    }
    RETURN_LONG(scheduleForPlugin(callable, (int)delay, (int)period, plugin, pluginLen));
}

PHP_METHOD(Bridge, cancelTask) {
    char* plugin;
    size_t pluginLen;
    zend_long id;
    ZEND_PARSE_PARAMETERS_START(2, 2)
    Z_PARAM_STRING(plugin, pluginLen)
    Z_PARAM_LONG(id)
    ZEND_PARSE_PARAMETERS_END();
    PhpRuntime& runtime = PhpRuntime::get();
    PhpPluginRecord* rec = runtime.record(std::string(plugin, pluginLen));
    cursestone::scheduler::ServerScheduler* scheduler =
        runtime.server() ? runtime.server()->getScheduler() : nullptr;
    if (!rec || !scheduler) {
        RETURN_FALSE;
    }
    bool cancelled = scheduler->cancel((uint64_t)id);
    auto& ids = rec->taskIds;
    ids.erase(std::remove(ids.begin(), ids.end(), (uint64_t)id), ids.end());
    RETURN_BOOL(cancelled);
}

PHP_METHOD(Bridge, registerCommand) {
    char* plugin;
    size_t pluginLen;
    char* name;
    size_t nameLen;
    zval* callable;
    char* description = nullptr;
    size_t descriptionLen = 0;
    char* permission = nullptr;
    size_t permissionLen = 0;
    ZEND_PARSE_PARAMETERS_START(3, 5)
    Z_PARAM_STRING(plugin, pluginLen)
    Z_PARAM_STRING(name, nameLen)
    Z_PARAM_ZVAL(callable)
    Z_PARAM_OPTIONAL
    Z_PARAM_STRING_OR_NULL(description, descriptionLen)
    Z_PARAM_STRING_OR_NULL(permission, permissionLen)
    ZEND_PARSE_PARAMETERS_END();
    if (!zend_is_callable(callable, 0, nullptr)) {
        zend_argument_type_error(3, "must be a valid callable");
        return;
    }
    PhpRuntime& runtime = PhpRuntime::get();
    PhpPluginRecord* rec = runtime.record(std::string(plugin, pluginLen));
    if (!rec || !runtime.nativePlugin() || !runtime.server() || !runtime.server()->getCommandMap()) {
        RETURN_FALSE;
    }
    auto command = std::make_unique<PhpCommand>(
        std::string(name, nameLen),
        description ? std::string(description, descriptionLen) : std::string(),
        permission ? std::string(permission, permissionLen) : std::string(), rec);
    command->setCallable(*callable);
    bool ok = cs::registries::registerCommand(
        runtime.nativePlugin(), std::move(command));
    RETURN_BOOL(ok);
}

const zend_function_entry kServerMethods[] = {
    PHP_ME(Server, getMotd, arginfo_server_getMotd, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getMaxPlayers, arginfo_server_getMaxPlayers, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getTps, arginfo_server_getTps, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getMspt, arginfo_server_getMspt, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getCurrentTick, arginfo_server_getCurrentTick, ZEND_ACC_PUBLIC)
    PHP_ME(Server, broadcast, arginfo_server_broadcast, ZEND_ACC_PUBLIC)
    PHP_ME(Server, dispatchCommand, arginfo_server_dispatchCommand, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getPlayer, arginfo_server_getPlayer, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getOnlinePlayers, arginfo_server_getOnlinePlayers, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getWorld, arginfo_server_getWorld, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getDefaultWorld, arginfo_server_getDefaultWorld, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getWorlds, arginfo_server_getWorlds, ZEND_ACC_PUBLIC)
    PHP_ME(Server, loadWorld, arginfo_server_loadWorld, ZEND_ACC_PUBLIC)
    PHP_ME(Server, unloadWorld, arginfo_server_unloadWorld, ZEND_ACC_PUBLIC)
    PHP_ME(Server, getScheduler, arginfo_server_getScheduler, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kPlayerMethods[] = {
    PHP_ME(Player, getName, arginfo_player_getName, ZEND_ACC_PUBLIC)
    PHP_ME(Player, getDisplayName, arginfo_player_getDisplayName, ZEND_ACC_PUBLIC)
    PHP_ME(Player, isOnline, arginfo_player_isOnline, ZEND_ACC_PUBLIC)
    PHP_ME(Player, isOp, arginfo_player_isOp, ZEND_ACC_PUBLIC)
    PHP_ME(Player, setOp, arginfo_player_setOp, ZEND_ACC_PUBLIC)
    PHP_ME(Player, isSneaking, arginfo_player_isSneaking, ZEND_ACC_PUBLIC)
    PHP_ME(Player, hasPermission, arginfo_player_hasPermission, ZEND_ACC_PUBLIC)
    PHP_ME(Player, getHealth, arginfo_player_getHealth, ZEND_ACC_PUBLIC)
    PHP_ME(Player, setHealth, arginfo_player_setHealth, ZEND_ACC_PUBLIC)
    PHP_ME(Player, getMaxHealth, arginfo_player_getMaxHealth, ZEND_ACC_PUBLIC)
    PHP_ME(Player, getGamemode, arginfo_player_getGamemode, ZEND_ACC_PUBLIC)
    PHP_ME(Player, setGamemode, arginfo_player_setGamemode, ZEND_ACC_PUBLIC)
    PHP_ME(Player, kick, arginfo_player_kick, ZEND_ACC_PUBLIC)
    PHP_ME(Player, sendMessage, arginfo_player_sendMessage, ZEND_ACC_PUBLIC)
    PHP_ME(Player, teleport, arginfo_player_teleport, ZEND_ACC_PUBLIC)
    PHP_ME(Player, getWorld, arginfo_player_getWorld, ZEND_ACC_PUBLIC)
    PHP_ME(Player, getPosition, arginfo_player_getPosition, ZEND_ACC_PUBLIC)
    PHP_ME(Player, getYaw, arginfo_player_getYaw, ZEND_ACC_PUBLIC)
    PHP_ME(Player, getPitch, arginfo_player_getPitch, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kWorldMethods[] = {
    PHP_ME(World, getName, arginfo_world_getName, ZEND_ACC_PUBLIC)
    PHP_ME(World, getSeed, arginfo_world_getSeed, ZEND_ACC_PUBLIC)
    PHP_ME(World, getTime, arginfo_world_getTime, ZEND_ACC_PUBLIC)
    PHP_ME(World, setTime, arginfo_world_setTime, ZEND_ACC_PUBLIC)
    PHP_ME(World, getBlockId, arginfo_world_getBlockId, ZEND_ACC_PUBLIC)
    PHP_ME(World, getBlockData, arginfo_world_getBlockData, ZEND_ACC_PUBLIC)
    PHP_ME(World, isRaining, arginfo_world_isRaining, ZEND_ACC_PUBLIC)
    PHP_ME(World, isThundering, arginfo_world_isThundering, ZEND_ACC_PUBLIC)
    PHP_ME(World, setWeather, arginfo_world_setWeather, ZEND_ACC_PUBLIC)
    PHP_ME(World, getDimension, arginfo_world_getDimension, ZEND_ACC_PUBLIC)
    PHP_ME(World, getSpawn, arginfo_world_getSpawn, ZEND_ACC_PUBLIC)
    PHP_ME(World, setSpawn, arginfo_world_setSpawn, ZEND_ACC_PUBLIC)
    PHP_ME(World, isChunkLoaded, arginfo_world_isChunkLoaded, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kEntityMethods[] = {
    PHP_ME(Entity, getRuntimeId, arginfo_entity_getRuntimeId, ZEND_ACC_PUBLIC)
    PHP_ME(Entity, getPosition, arginfo_entity_getPosition, ZEND_ACC_PUBLIC)
    PHP_ME(Entity, getYaw, arginfo_entity_getYaw, ZEND_ACC_PUBLIC)
    PHP_ME(Entity, getPitch, arginfo_entity_getPitch, ZEND_ACC_PUBLIC)
    PHP_ME(Entity, isPlayer, arginfo_entity_isPlayer, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kLoggerMethods[] = {
    PHP_ME(Logger, info, arginfo_logger_info, ZEND_ACC_PUBLIC)
    PHP_ME(Logger, warn, arginfo_logger_warn, ZEND_ACC_PUBLIC)
    PHP_ME(Logger, error, arginfo_logger_error, ZEND_ACC_PUBLIC)
    PHP_ME(Logger, debug, arginfo_logger_debug, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kConfigMethods[] = {
    PHP_ME(Config, get, arginfo_config_get, ZEND_ACC_PUBLIC)
    PHP_ME(Config, getInt, arginfo_config_getInt, ZEND_ACC_PUBLIC)
    PHP_ME(Config, getBool, arginfo_config_getBool, ZEND_ACC_PUBLIC)
    PHP_ME(Config, getFloat, arginfo_config_getFloat, ZEND_ACC_PUBLIC)
    PHP_ME(Config, set, arginfo_config_set, ZEND_ACC_PUBLIC)
    PHP_ME(Config, setInt, arginfo_config_setInt, ZEND_ACC_PUBLIC)
    PHP_ME(Config, setBool, arginfo_config_setBool, ZEND_ACC_PUBLIC)
    PHP_ME(Config, setFloat, arginfo_config_setFloat, ZEND_ACC_PUBLIC)
    PHP_ME(Config, has, arginfo_config_has, ZEND_ACC_PUBLIC)
    PHP_ME(Config, remove, arginfo_config_remove, ZEND_ACC_PUBLIC)
    PHP_ME(Config, save, arginfo_config_save, ZEND_ACC_PUBLIC)
    PHP_ME(Config, reload, arginfo_config_reload, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kSenderMethods[] = {
    PHP_ME(CommandSender, getName, arginfo_sender_getName, ZEND_ACC_PUBLIC)
    PHP_ME(CommandSender, isOp, arginfo_sender_isOp, ZEND_ACC_PUBLIC)
    PHP_ME(CommandSender, isPlayer, arginfo_sender_isPlayer, ZEND_ACC_PUBLIC)
    PHP_ME(CommandSender, sendMessage, arginfo_sender_sendMessage, ZEND_ACC_PUBLIC)
    PHP_ME(CommandSender, hasPermission, arginfo_sender_hasPermission, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kSchedulerMethods[] = {
    PHP_ME(Scheduler, scheduleDelayedTask, arginfo_scheduler_scheduleDelayedTask, ZEND_ACC_PUBLIC)
    PHP_ME(Scheduler, scheduleRepeatingTask, arginfo_scheduler_scheduleRepeatingTask,
           ZEND_ACC_PUBLIC)
    PHP_ME(Scheduler, scheduleDelayedRepeatingTask,
           arginfo_scheduler_scheduleDelayedRepeatingTask, ZEND_ACC_PUBLIC)
    PHP_ME(Scheduler, cancelTask, arginfo_scheduler_cancelTask, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kEventHandleMethods[] = {
    PHP_ME(EventHandle, cancel, arginfo_eventhandle_cancel, ZEND_ACC_PUBLIC)
    PHP_ME(EventHandle, isCancelled, arginfo_eventhandle_isCancelled, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kEventBaseMethods[] = {
    PHP_ME(Event, cancel, arginfo_eventbase_cancel, ZEND_ACC_PUBLIC)
    PHP_ME(Event, isCancelled, arginfo_eventbase_isCancelled, ZEND_ACC_PUBLIC)
    PHP_FE_END
};

const zend_function_entry kBridgeMethods[] = {
    PHP_ME(Bridge, log, arginfo_bridge_log, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_ME(Bridge, dataFolder, arginfo_bridge_dataFolder, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_ME(Bridge, pluginLogger, arginfo_bridge_pluginLogger, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_ME(Bridge, pluginConfig, arginfo_bridge_pluginConfig, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_ME(Bridge, releasePlugin, arginfo_bridge_releasePlugin, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_ME(Bridge, scheduleTask, arginfo_bridge_scheduleTask, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_ME(Bridge, cancelTask, arginfo_bridge_cancelTask, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_ME(Bridge, registerCommand, arginfo_bridge_registerCommand, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_ME(Bridge, markListener, arginfo_bridge_markListener, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_FE_END
};

void makeInto(zval* out, zend_class_entry* ce, void* ptr, zend_object_handlers* handlers) {
    auto* obj = static_cast<NativeAny*>(emalloc(sizeof(NativeAny) +
                                               zend_object_properties_size(ce)));
    obj->ptr = ptr;
    zend_object_std_init(&obj->std, ce);
    object_properties_init(&obj->std, ce);
    obj->std.handlers = handlers;
    ZVAL_OBJ(out, &obj->std);
}

} // namespace

void makeServerInto(zval* out, cs::Server* server) {
    makeInto(out, ce_server, server, &g_handlers);
}
void makePlayerInto(zval* out, cursestone::Player* player) {
    makeInto(out, ce_player, player, &g_handlers);
}
void makeWorldInto(zval* out, cursestone::world::World* world) {
    makeInto(out, ce_world, world, &g_handlers);
}
void makeEntityInto(zval* out, cursestone::entity::Entity* entity) {
    makeInto(out, ce_entity, entity, &g_handlers);
}
void makeSenderInto(zval* out, cursestone::CommandSender* sender) {
    makeInto(out, ce_sender, sender, &g_handlers);
}
void makeLoggerInto(zval* out, cs::Logger* logger) {
    makeInto(out, ce_logger, logger, &g_handlers);
}
void makeConfigInto(zval* out, cs::Config* config) {
    makeInto(out, ce_config, config, &g_handlers);
}
void makeSchedulerInto(zval* out, cursestone::scheduler::ServerScheduler* scheduler) {
    makeInto(out, ce_scheduler, scheduler, &g_handlers);
}
void makeEventHandleInto(zval* out, const EventHandleData& data) {
    auto* stored = new EventHandleData(data);
    makeInto(out, ce_event_handle, stored, &g_eventHandleHandlers);
}
void destroyZval(zval* z) {
    zval_ptr_dtor(z);
}

void registerClasses() {
    initHandlers();

    zend_class_entry tmp;

    INIT_CLASS_ENTRY(tmp, "cs\\Server", kServerMethods);
    ce_server = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\Player", kPlayerMethods);
    ce_player = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\World", kWorldMethods);
    ce_world = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\Entity", kEntityMethods);
    ce_entity = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\Logger", kLoggerMethods);
    ce_logger = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\Config", kConfigMethods);
    ce_config = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\CommandSender", kSenderMethods);
    ce_sender = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\Scheduler", kSchedulerMethods);
    ce_scheduler = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\EventHandle", kEventHandleMethods);
    ce_event_handle = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\Bridge", kBridgeMethods);
    ce_bridge = zend_register_internal_class(&tmp);

    INIT_CLASS_ENTRY(tmp, "cs\\event\\Event", kEventBaseMethods);
    ce_event_base = zend_register_internal_class(&tmp);
    ce_event_base->ce_flags |= ZEND_ACC_ABSTRACT;
    zend_declare_property_null(ce_event_base, ZEND_STRL("handle"), ZEND_ACC_PUBLIC);

    eventbridge::registerEventClasses(ce_event_base);
}

} // namespace api
} // namespace phpbridge
