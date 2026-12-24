#pragma once

#include <vise.h>

namespace fast::vise {

// Startup shared by the VISE plugin entry (plugin.cpp) and the standalone
// self-host DLL (selfhost.cpp). The self-host builds its own vise_host_api_v1
// and hands it in here, so all menu/gameplay logic is reused unchanged.
vise_status_t plugin_init(const vise_host_api_v1* api);

// Shutdown, mirrors plugin_init. Safe to call with a null/unmatched api.
void plugin_deinit(const vise_host_api_v1* api);

} // namespace fast::vise