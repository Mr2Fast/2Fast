<p align="center">
  <img src="assets/branding/veyron.png" alt="Veyron logo" width="128">
</p>

<h1 align="center">Veyron</h1>

<p align="center">
  A compact mod menu for offline GTA VI story mode, built on the VISE plugin SDK.
</p>

<p align="center">
  <a href="https://fluxer.gg/JafHQNAH"><img src="https://img.shields.io/badge/Fluxer-join%20the%20community-ff76aa" alt="Join the Veyron community on Fluxer"></a>
  <a href="https://github.com/itzdaimy/Veyron/actions/workflows/ci.yml"><img src="https://github.com/itzdaimy/Veyron/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI status"></a>
  <a href="https://github.com/itzdaimy/Veyron/releases/latest"><img src="https://img.shields.io/github/v/release/itzdaimy/Veyron?sort=semver&label=release" alt="Latest release"></a>
  <a href="https://github.com/itzdaimy/Veyron/releases"><img src="https://img.shields.io/github/downloads/itzdaimy/Veyron/total" alt="Downloads"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue" alt="MIT license"></a>
</p>

<p align="center">
  <img src="assets/screenshots/home.png" alt="Veyron home page" width="270">
  <img src="assets/screenshots/player.png" alt="Player page with toggles" width="270">
  <img src="assets/screenshots/teleport.png" alt="Teleport page" width="270">
</p>

This project is in early development and contributions are highly appericiated

Veyron opens a small panel in the top-left corner while the world keeps running. You can still walk, look around and drive with it open, and it works the same on keyboard and controller.

## Features

- **Player**: clear wanted level and lingering heat, God mode, Never wanted, Infinite stamina
- **Vehicle**: spawn any of 329 cars by class, search, favorites or recent, with warp in, delete previous, unlocked & ready and tracker removal; repair, wash, Vehicle god mode, Auto flip
- **Teleport**: to your waypoint, to 18 landmarks, and undo
- **World**: set the time of day
- **Settings**: UI scale, panel opacity and remembered toggles, saved to `Veyron.ini` with your spawn options, favorites and recent cars
- Full controller support, with native DualSense and DualSense Edge input over USB or Bluetooth
- Button prompts that follow the device you are using
- Optional photo header from your own screenshot
- Built-in updater that asks before installing a new release, with a setting to turn it off

## Compatibility

| | Supported |
| --- | --- |
| Game | GTA VI 1.0.2.1, offline story mode |
| Plugin host | VISE 0.9.5 (ABI 1.10) |
| System | Windows 10 or 11, x64 |

Veyron checks the game build at startup and stays inactive on anything else.

## Install

1. Download `Veyron-<version>-windows-x64.zip` from the [latest release](https://github.com/itzdaimy/Veyron/releases/latest).
2. Close the game and copy `Veyron.asi` into your VISE `plugins` folder.
3. Load story mode and press **F3**.

See the [installation guide](documentation/installation.md) for checksums, updating and removal.

## Controls

| Action | Keyboard | Controller |
| --- | --- | --- |
| Open or close | F3 | Use F3 |
| Move the selection | Up, Down | D-pad |
| Change a value | Left, Right | D-pad |
| Select | Enter | Cross, A |
| Back, or close on Home | Backspace | Circle, B |

The menu only reserves these buttons while it is open. Everything else keeps controlling the game. See [using the menu](documentation/usage.md) for every option.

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

Join the [Veyron community on Fluxer](https://fluxer.gg/JafHQNAH) for help, feedback and updates.

## Contributing

Bug reports, ideas and pull requests are welcome. Read the [contributing guide](CONTRIBUTING.md) first. Veyron is for offline story mode only, so online features will not be accepted.

## License

Veyron is released under the [MIT License](LICENSE). It uses the VISE SDK and the landmark coordinates, vehicle catalog and photo table from VISE Menu, all under the MIT License. Vehicle photos are read from your own game files by Kerosene's TTPF reader, which includes a port of [bcpack-rs](https://github.com/Ahmet-Dedeler/bcpack-rs) by Ahmet Dedeler. See [third-party notices](THIRD_PARTY_NOTICES.md).

Veyron is a fan project. It is not affiliated with or endorsed by Rockstar Games or Take-Two Interactive. Grand Theft Auto is a trademark of Take-Two Interactive.
