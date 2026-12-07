// PhpRuntime — the embedded PHP 8.3 engine inside the PHPBridge plugin.
//
// php_embed_init() runs exactly once per process (SINIT + MINIT + RINIT);
// a /plugins reload restarts the REQUEST (php_request_shutdown /
// php_request_startup) instead of re-initializing the engine. Class and
// function tables survive the restart, so the runtime only re-runs the
// plugin scan on top of the still-declared bootstrap code.
//
// Threading: every entry point runs on the server main thread (plugin
// hooks, event dispatch, scheduler tasks and command execution all run
// there), so the engine needs no locking. The embed SAPI is built NTS.
#pragma once

#include <main/php.h>

// winnt.h defines VOID as void, which breaks the SDK's DamageCause
// enumerator of the same name on MSVC; plugin code never needs the
// Windows typedef, so the macro is dropped for the whole TU.
#undef VOID

#include "cursestone/Config.h"
#include "cursestone/Logger.h"
#include "cursestone/Plugin.h"
#include "cursestone/Server.h"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <cstdint>

namespace phpbridge {

// One PHP plugin's native side. Listeners are stored PHP-side and die
// with the request; commands and scheduled tasks are native objects that
// must be released through the record.
struct PhpPluginRecord {
    std::string name;
    std::string dataFolder;
    std::unique_ptr<cs::Logger> logger;
    std::unique_ptr<cs::Config> config;
    std::vector<uint64_t> taskIds;
};

class PhpRuntime {
  public:
    static PhpRuntime& get();

    PhpRuntime(const PhpRuntime&) = delete;
    PhpRuntime& operator=(const PhpRuntime&) = delete;

    // Initializes the engine once, starts the first request and boots the
    // PHP plugins out of the plugins folder. Returns false when the
    // engine could not start; the server must keep running either way.
    bool boot(const std::string& pluginsDir, cs::Logger& log, cs::Config& cfg,
              cs::Server* server);

    // Reload path: disables the PHP plugins, releases their native
    // records, shuts the request down and starts a fresh one.
    void restartRequest();

    // Disable path: same as restartRequest but leaves the engine idle.
    void disableAndShutdown();

    bool requestActive() const {
        return requestActive_;
    }
    bool phpReady() const {
        return phpReady_;
    }

    cs::Server* server() {
        return server_;
    }
    cs::Logger* log() {
        return log_;
    }
    // The native PHPBridge cs::Plugin instance; the owner tag every command
    // registration hands to the core.
    cs::Plugin* nativePlugin() {
        return nativePlugin_;
    }
    void setNativePlugin(cs::Plugin* plugin) {
        nativePlugin_ = plugin;
    }

    // Returns the record for @p name, creating it (and the plugin's data
    // folder) on demand; nullptr when the name is invalid.
    PhpPluginRecord* record(const std::string& name);
    // The plugin's config.yml lives in its data folder and is created on
    // first use (cs::Config needs the path at construction).
    cs::Config* recordConfig(PhpPluginRecord& rec);
    // Releases the record's native registrations, then erases it.
    void releaseRecord(const std::string& name);
    void releaseAll();

    // Calls a namespaced PHP free function; the name must already be the
    // lowercase form PHP stores ("cursestone\\cursestone_boot"). Logs and
    // clears any PHP exception or bailout. False when the call failed.
    bool callPhp(const char* functionName, zval* params, uint32_t argc);
    // Logs the active PHP exception (if any) and clears it.
    void logCaughtException(const char* where);

  private:
    PhpRuntime() = default;

    bool startEngine(const std::string& pluginsDir, cs::Logger& log, cs::Config& cfg);
    bool startRequest();
    void stopRequest();
    bool evalBootstrap();
    bool bootPlugins();
    void logException(const char* where);

    bool phpReady_ = false;
    bool requestActive_ = false;
    bool bootstrapEvaluated_ = false;
    cs::Server* server_ = nullptr;
    cs::Logger* log_ = nullptr;
    cs::Plugin* nativePlugin_ = nullptr;
    std::string pluginsDir_;
    std::unordered_map<std::string, std::unique_ptr<PhpPluginRecord>> records_;
};

} // namespace phpbridge
