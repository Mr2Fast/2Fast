# Building from source

## Requirements

- Windows 10 or 11, x64
- Visual Studio 2022 or newer with the **Desktop development with C++** workload and a Windows SDK
- CMake 3.24 or newer
- Internet access on the first configure, to download the VISE SDK

## Build

From the repository root:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The plugin is written to `build/Release/2Fast.asi`. A standalone build also writes `build/Release/2Fast.dll` and `build/Release/2FastLoader.exe`, which carry the plugin embedded and inject it into a running game without VISE. 2Fast only builds for Windows x64, and configuring for anything else stops with an error.

### VISE SDK

CMake downloads the [VISE 0.9.5 Developer SDK](https://github.com/letilav0/VISE/releases/tag/v0.9.5) and checks it against a pinned SHA-256. To configure without internet access, download the archive once and point CMake at it:

```powershell
cmake -S . -B build -A x64 "-DVISE_SDK_ARCHIVE=C:/path/to/VISE-Developer-SDK-0.9.5-windows-x64.zip"
```

The archive must match the pinned hash.

## Tests

All tests run offline, without the game.

| Test | What it checks |
| --- | --- |
| `sdk_host` | The built plugin loads, ticks and shuts down in the VISE SDK host |
| `callbacks` | Plugin callbacks against a simulated live host: registration, focus, stale frames, input reservation, settings files and reloads |
| `gameplay` | Repair, wanted level and time of day against a simulated game |
| `toggles` | Each toggle applying, re-applying and undoing itself |
| `teleport` | Waypoint, landmark, undo and cancel flows, including ground and water probes |
| `heat` | The heat record search with synthetic memory |
| `online` | The online session probe and player pool against a simulated game |
| `catalog` | Vehicle catalog search, favorites and recent lists |
| `spawn` | The spawn request flow against a simulated game |
| `vehicle_shim` | The standalone vehicle-create shim: request fill, result mapping and the submit pattern scan |
| `loadout` | Weapon and item lists and giving |
| `navigation` | Menu navigation, the page tree and selection state |
| `preview` | The car photo cache, picture store and canvas |
| `update` | Release parsing, version handling, download and install flows |
| `dualsense` | DualSense USB and Bluetooth report parsing |
| `layout` | Menu layout at 720p, 1080p, 1440p and ultrawide |

The `layout` test also renders preview images such as `home.png`, `player.png` and `teleport.png` into the build folder. Shapes are approximated with GDI+, while text uses Chakra Petch for titles and Inter for rows. CI uploads them as the `menu-previews` artifact on every run.

With a DualSense plugged in, an optional hardware check opens and releases the controller three times:

```powershell
cmake --build build --config Release --target dualsense_device
.\build\Release\dualsense_device.exe
```

## Packaging

To build the same zip the release workflow publishes:

```powershell
.\scripts\package.ps1 -BuildDir build
```

The zip, a loose `2Fast.asi`, a loose `2FastLoader.exe`, `SHA256SUMS.txt` and `update.json` are written to `bin/dist`. The version comes from `project(2Fast VERSION …)` in `CMakeLists.txt`.

## Project layout

| Path | Contents |
| --- | --- |
| `src/vise` | Plugin entry, VISE callbacks, the standalone self-host and menu input reservation |
| `src/loader` | `2FastLoader.exe`, the standalone mid-game injector |
| `src/menu` | Menu state, pages and the HUD overlay |
| `src/menu/render` | Drawing helpers, wordmark, icons and the header image |
| `src/menu/render/text` | Embedded fonts, text rendering and the label cache |
| `src/gameplay` | Toggles and one-time actions |
| `src/gameplay/law` | Wanted level and heat |
| `src/gameplay/travel` | Teleport and landmarks |
| `src/input` | Menu navigation and DualSense parsing |
| `src/input/windows` | DualSense HID, SDL3 and XInput readers |
| `src/settings` | `2Fast.ini` loading and saving |
| `src/platform` | Windows helpers |
| `src/preview` | Car photo cache, picture store and canvas |
| `src/update` | GitHub update check, download, hash check and install |
| `src/third_party` | Vendored third-party code, the TTPF reader |
| `tests` | Offline tests, organized like `src` |
| `assets/fonts` | Chakra Petch and Inter, compiled into `2Fast.asi` |
| `assets/branding` | Logo and banner. `banner-header.jpg` is the built-in header, a 960×220 crop of `banner.png` compiled into `2Fast.asi` |
| `cmake` | Build helper that embeds the fonts and header image |
| `scripts` | Packaging and release helpers |
