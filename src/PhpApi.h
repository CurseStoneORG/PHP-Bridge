// PhpApi — the internal cs\* PHP classes the bridge registers.
//
// Every class is an internal class whose object slot carries a native
// pointer (cs::Server*, cursestone::Player*, ...). They are created only
// by the C++ side; user code never constructs them.
#pragma once

#include <main/php.h>

// winnt.h defines VOID as void, which breaks the SDK's DamageCause
// enumerator of the same name on MSVC; plugin code never needs the
// Windows typedef, so the macro is dropped for the whole TU.
#undef VOID

namespace cursestone {
class Player;
class CommandSender;
namespace scheduler {
class ServerScheduler;
}
namespace world {
class World;
}
namespace entity {
class Entity;
}
namespace item {
struct ItemStack;
}
} // namespace cursestone

namespace cs {
class Config;
class Logger;
class Server;
}

namespace phpbridge {
namespace api {

// Declares every cs\* class (services, the event base and the event
// classes from the EventBridge table). Called once per process, right
// after php_embed_init.
void registerClasses();

// Object factories. Each fills @p out with a fresh wrapper object holding
// the native pointer. Only valid while a PHP request is active.
void makeServerInto(zval* out, cs::Server* server);
void makePlayerInto(zval* out, cursestone::Player* player);
void makeWorldInto(zval* out, cursestone::world::World* world);
void makeEntityInto(zval* out, cursestone::entity::Entity* entity);
void makeSenderInto(zval* out, cursestone::CommandSender* sender);
void makeLoggerInto(zval* out, cs::Logger* logger);
void makeConfigInto(zval* out, cs::Config* config);
void makeSchedulerInto(zval* out, cursestone::scheduler::ServerScheduler* scheduler);
// An event handle wraps a cancellable native event; both function pointers
// may be null for events that cannot cancel.
struct EventHandleData {
    void* event;
    void (*setCancelled)(void* event, bool cancelled);
    bool (*isCancelled)(void* event);
};
void makeEventHandleInto(zval* out, const EventHandleData& data);

void destroyZval(zval* z);

} // namespace api
} // namespace phpbridge
