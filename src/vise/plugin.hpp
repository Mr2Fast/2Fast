#pragma once

#include <vise.h>

#include <atomic>

namespace fast::vise {

// True while the thread running a menu cycle holds a valid game-script TLS
// context. The standalone self-host stores its real state here at the top of
// every cycle; gameplay natives read script state through the caller's TLS,
// so they fault without it. The plugin gates every native-touching action on
// this flag. The VISE host path always drives ticks from a script context, so
// the default true leaves it untouched.
inline std::atomic<bool> script_current{true};

// Startup shared by the VISE plugin entry (plugin.cpp) and the standalone
// self-host DLL (selfhost.cpp). The self-host builds its own vise_host_api_v1
// and hands it in here, so all menu/gameplay logic is reused unchanged.
vise_status_t plugin_init(const vise_host_api_v1* api);

// Shutdown, mirrors plugin_init. Safe to call with a null/unmatched api.
void plugin_deinit(const vise_host_api_v1* api);

} // namespace fast::vise