#pragma once

#include <vise.hpp>

namespace fast::dump {

// Result of scanning the filesystem for FasterMP server resource folders
// (any directory containing a resource.toml marker) and copying them out.
struct Report {
    bool done = false;
    bool empty = false;
    unsigned resources = 0;
    unsigned files = 0;
    char folder[96] = {};
};

// Scans known locations, copies every resource folder into the dump folder,
// and writes a manifest. Best-effort: the host has no file API, so this uses
// std::filesystem and Win32 directly inside the plugin.
Report run(vise::Host host) noexcept;

}