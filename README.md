<p align="center">
  <img src="assets/branding/2fast.png" alt="2Fast logo" width="128">
</p>

<h1 align="center">2Fast</h1>

> **⚠️ This repo is archived — development moved to [2FastV2](https://github.com/Mr2Fast/2FastV2).**
> 2FastV2 is rebuilt from the Reverse sources with a ScriptHookVI injection backbone. All future work happens there.

<p align="center">
  A compact mod menu for GTA VI story mode and FasterMP-style online sessions, built on the VISE plugin SDK.
</p>

<p align="center">
  <a href="https://github.com/Mr2Fast/2Fast/actions/workflows/ci.yml"><img src="https://github.com/Mr2Fast/2Fast/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI status"></a>
  <a href="https://github.com/Mr2Fast/2Fast/releases/latest"><img src="https://img.shields.io/github/v/release/Mr2Fast/2Fast?sort=semver&label=release" alt="Latest release"></a>
  <a href="https://github.com/Mr2Fast/2Fast/releases"><img src="https://img.shields.io/github/downloads/Mr2Fast/2Fast/total" alt="Downloads"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue" alt="MIT license"></a>
</p>

<p align="center">
  <img src="assets/screenshots/home.png" alt="2Fast home page" width="270">
  <img src="assets/screenshots/player.png" alt="Player page with toggles" width="270">
  <img src="assets/screenshots/teleport.png" alt="Teleport page" width="270">
</p>

This project is in early development and contributions are highly appreciated

2Fast opens a small panel in the top-left corner on its own as soon as the mod loads, while the world keeps running. You can still walk, look around and drive with it open, and it works the same on keyboard and controller. Insert toggles the panel shut and open again.

## Features

- **Player**: god mode, never wanted, infinite stamina, no ragdoll, fast run, infinite ammo, explosive ammo, and a one-tap heal
- **Vehicle**: spawn any of 329 cars by search, favorites, recent or class, with warp-in, delete-previous, unlock & ready and tracker-removal options; plus repair, wash, Vehicle god mode and Auto flip
- **Loadout**: hand yourself any weapon or item, one at a time or all at once
- **Teleport**: to your waypoint, to any of 450 landmarks, to a place category, to an online player, and undo
- **World**: set the time of day, switch between seven weather types, and freeze time
- **Aim**: lock-on aimbot with bone choice, aim cone, lock priority, line of sight, prediction and auto-fire
- **Esp**: online player markers with index tags, distance, health rails and three visual styles
- **Online**: FasterMP session roster with teleport to players, live session status on Home, and ESP and aimbot that include online players
- **Server**: dump the server's resources into a `2Fast-server-dump` folder
- **Settings**: UI scale, panel opacity, remembered toggles and an Online players scan switch, saved to `2Fast.ini` with your spawn options, favorites and recent cars
- **Controls**: every menu key is rebindable, and button prompts follow the device you are using
- Full controller support, with native DualSense and DualSense Edge input over USB or Bluetooth
- Optional photo header from your own screenshot
- Built-in updater that asks before installing a new release — off until you turn it on in Settings

Everything that acts on the game starts off. Toggles, the photo header, the updater and the online player scan are all opt-in from Settings, and Restore defaults keeps your toggles, favorites and recent cars while resetting the rest.

## Compatibility

| | Supported |
| --- | --- |
| Game | GTA VI 1.0.2.1, story mode and FasterMP-style online sessions |
| Plugin host | VISE 0.9.5 (ABI 1.10) |
| Standalone | `2FastLoader.exe` injects `2Fast.dll` mid-game, no VISE needed |
| System | Windows 10 or 11, x64 |

2Fast checks the game build at startup and stays inactive on anything else.

## Install

2Fast ships two ways: the VISE plugin, which is what the release zip carries, and a standalone mode that injects into an already-running game without VISE.

**VISE plugin**

1. Download `2Fast-<version>-windows-x64.zip` from the [latest release](https://github.com/Mr2Fast/2Fast/releases/latest).
2. Close the game and copy `2Fast.asi` into your VISE `plugins` folder.
3. Load story mode or join an online session. The menu opens on its own; **Insert** toggles it.

See the [installation guide](documentation/installation.md) for checksums, updating and removal.

**Standalone, mid-game injection**

The release ships `2FastLoader.exe` with the plugin embedded: download it, start the game and run the loader — no VISE host, no build and no separate DLL. It injects `2Fast.dll` mid-game and tails the plugin log live (`2fast_selfhost.log` next to the loader), so you see the menu boot and every action:

```powershell
.\2FastLoader.exe            # inject, then tail the plugin log live
.\2FastLoader.exe inject     # inject and exit once confirmed
.\2FastLoader.exe eject      # unload the injected DLL
.\2FastLoader.exe --help     # all modes, including injecting by pid or name
```

A source build produces the same loader under `build\Release`. See [building from source](documentation/building.md).

## Controls

| Action | Keyboard | Controller |
| --- | --- | --- |
| Open or close | Insert | Use Insert |
| Move the selection | Up, Down | D-pad |
| Change a value | Left, Right | D-pad |
| Select | Enter | Cross, A |
| Back, or close on Home | Backspace | Circle, B |
| Pin the selected car to favorites | F | Square, X |

The menu opens on its own when 2Fast loads, and Insert toggles it shut and open again. Every key above is rebindable on the Controls page. The menu only reserves these buttons while it is open, so everything else keeps controlling the game. See [using the menu](documentation/usage.md) for every option.

## Documentation

- [Installation](documentation/installation.md)
- [Using the menu](documentation/usage.md)
- [Configuration](documentation/configuration.md)
- [Troubleshooting](documentation/troubleshooting.md)
- [Building from source](documentation/building.md)
- [Releasing](documentation/releasing.md)
- [Changelog](CHANGELOG.md)

## Building

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

You need Visual Studio 2022 or newer with the C++ desktop workload and CMake 3.24 or newer. The VISE SDK is downloaded and verified automatically. See [building from source](documentation/building.md).

## Community

No community server yet. Open an issue on the repository for help, feedback and updates.

## Contributing

Bug reports, ideas and pull requests are welcome. Read the [contributing guide](CONTRIBUTING.md) first. 2Fast targets story mode and FasterMP-style online sessions, so online features are welcome.

## Credits

Straight up, 2Fast stands on other people's shoulders:

- [itzdaimy/Veyron](https://github.com/itzdaimy/Veyron) — the menu 2Fast started from. Same bones, new paint: rebranded, reworded and rebuilt, but the structure and ideas are Veyron's.
- [VISE](https://github.com/letilav0/VISE) and its vise-menu — the plugin host 2Fast loads into, plus the teleport landmark coordinates, the vehicle catalog and the photo table, all MIT.
- [ViceHook](https://github.com/0x000NULL/vicehook) — the script hook bridge 2Fast talks through, and the story/mission list data behind it (MIT).
- [Kerosene](https://github.com/ACDevkit/Kerosene)'s TTPF reader, including its port of [bcpack-rs](https://github.com/Ahmet-Dedeler/bcpack-rs) by Ahmet Dedeler — reads the game's vehicle textures. The photo research also credits afkarxyz.
- Pricedown by Typodermic Fonts — the lettering behind the wordmark, free for personal and commercial use.

Full license texts live in [third-party notices](THIRD_PARTY_NOTICES.md).

## License

2Fast is released under the [MIT License](LICENSE). It uses the VISE SDK and the landmark coordinates, vehicle catalog and photo table from VISE Menu, all under the MIT License. Vehicle photos are read from your own game files by Kerosene's TTPF reader, which includes a port of [bcpack-rs](https://github.com/Ahmet-Dedeler/bcpack-rs) by Ahmet Dedeler. See [third-party notices](THIRD_PARTY_NOTICES.md).

2Fast is a fan project. It is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive. Grand Theft Auto is a trademark of Take-Two Interactive.
