#pragma once

namespace fast::selfhost {

// Installs the standalone host: builds a self-made vise_host_api_v1 (no VISE),
// boots the menu through fast::vise::plugin_init on a worker thread, then drives
// the tick/hud/key callbacks and renders the overlay over the game window.
// Intended to be called from DllMain(DLL_PROCESS_ATTACH). Returns true once the
// worker thread is running.
bool install();

// Stops the worker thread and tears the host down. Idempotent; safe to call
// when install() never succeeded. Intended for DllMain(DLL_PROCESS_DETACH).
void shutdown();

// True while the worker thread is running.
bool running();

} // namespace fast::selfhost