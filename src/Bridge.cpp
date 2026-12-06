// Bridge.cpp — the native PHPBridge plugin entry point.
//
// The class-based plugin style (cs::Plugin + CS_PLUGIN) is used because
// the C ABI table does not expose event listening. onLoad boots the
// embedded PHP engine; onDisable disables the PHP plugins and parks the
// engine (php_embed_init runs once per process — the library is linked
// with -Wl,-z,nodelete so the server's dlclose on reload never unloads
// it, and the next load just restarts the PHP request).
#include "EventBridge.h"
#include "PhpRuntime.h"

#include "cursestone/Plugin.h"

namespace phpbridge {
namespace {

class PhpBridgePlugin : public cs::Plugin {
  public:
    bool onLoad() override {
        PhpRuntime::get().setNativePlugin(this);
        // The native listeners are installed once per process; they no-op
        // while no PHP request is active, so they sit quietly across
        // reloads.
        eventbridge::installListeners();
        return PhpRuntime::get().boot(pluginsDir(), getLogger(), getConfig(), getServer());
    }

    void onDisable() override {
        PhpRuntime::get().disableAndShutdown();
    }

  private:
    // PHP plugins load out of the server's plugins folder (as folders or
    // .phar archives); the location is overridable for setups that keep
    // them elsewhere.
    std::string pluginsDir() const {
        return getConfig().get("plugins-dir", "plugins");
    }
};

} // namespace
} // namespace phpbridge

CS_PLUGIN(phpbridge::PhpBridgePlugin, "PHPBridge", "1.0.0", "CurseStoneORG")
