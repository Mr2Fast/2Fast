# Changelog

All notable changes to 2Fast are listed here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and 2Fast uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.6.1] - 2026-12-25

### Fixed

- The menu no longer freezes when a game call blocks inside its cycle. A cycle that holds the menu busy for more than four seconds is force-released once, the stuck thread is named in the log, and the menu keeps running.
- A force-released cycle can no longer clobber a newer one: every force-release stamps a generation on the cycle, and the still-blocked cycle only releases the busy flag while its generation matches, so a stale cycle leaves the current owner alone and two cycles cannot stack on the game's script state.
- Crashes name themselves. Every unhandled fault and menu-cycle fault now logs the access direction (read, write or execute), the fault target and a backtrace resolved to module and offset, so a game-engine crash can be told apart from a menu native without symbols. Cycle faults are logged for the first five and every five hundredth fault, so one broken native cannot flood the log.

## [0.6.0] - 2026-12-25

### Added

- Standalone mode: 2Fast no longer needs VISE. `2Fast.dll` hosts the whole menu itself, and the new `2FastLoader.exe` injects it into a running game with a double-click. The loader can also watch a live game and tail the plugin log, and every exit path pauses so you can read what happened.
- The menu opens by itself the moment 2Fast loads, while the world keeps running. Insert still toggles it shut and open again.
- Loadout page: hand yourself any weapon or item from the game's own lists, one at a time or all at once.
- Teleport grew up: 450 landmarks grouped into 12 place categories, plus waypoints, online players and undo.
- World controls: set the time of day, switch between seven weather types and freeze time.
- New player options: explosive ammo, a one-tap heal, no ragdoll, infinite stamina, infinite ammo and fast run.
- Online sessions detect FasterMP stand-ins on any ped model and read the player pool, so online interactions work in FasterMP-style sessions.

### Changed

- Everything that acts on the game now starts off: the photo header, the updater and the new online player scan default to off. Settings gained an Online players switch that watches the player pool once a second while you are online.
- The plugin tick logs a proof-of-life line every 30 seconds with session state, which tells a frozen game apart from a stuck menu cycle.
- The README and installation guide now match what ships: the full feature list, auto-open behavior, rebindable keys with the pin key, and the standalone loader install path.
- Menu text, prompts and dialogs no longer carry VISE's name; everything reads as 2Fast.

### Fixed

- Spawning works on this build. The plugin now finds the game's vehicle create-queue submit function with a byte pattern at startup and feeds it the VISE create-vehicle request layout, so cars spawn instead of reporting "Spawn unavailable in this build". The spawner also logs every request and the reason a spawn failed, so a bad spawn names itself in the log.
- The game no longer freezes or crashes when the menu loads alongside it. The menu cycle drives on the game's own thread with full script context, native hashes resolve against the title image, the script current is scanned across every thread-local slot, and a timer fallback keeps the tick alive when the ped native goes quiet. When the game loads slowly, the fallback worker drives the menu but hands it straight back to the game's threads once they wake, and every gameplay action waits for the world instead of half-running and faulting.
- The plugin log no longer freezes while the loader tails it. The loader opens the log with read, write and delete sharing, and the plugin appends through a shared open, so heartbeats and menu lines keep flowing while you watch.
- Online player pools release their game lock even when a game call faults, so a leaked pool mutex can no longer freeze an online session.
- Every unhandled crash now writes its code, address and thread into the plugin log before Windows takes over.
- The loader injects into `game_scarlett_master.exe` alongside `vodka.exe`, so every FasterMP launch path gets 2Fast.

## [0.5.1] - 2026-12-22

### Changed

- The menu window shows up to 11 rows instead of 4, so the Home page fits on screen without scrolling. The panel grows to fit the page it shows, and long car lists still scroll.

## [0.5.0] - 2026-12-22

### Added

- Works in FasterMP-style online sessions: Home shows live session status next to Online, the Online page lists the roster, ESP and the aimbot include online players, and `vise.log` announces when a session is detected.
- Aimbot with options for enable, aim bone, smoothing, range, target filter, only-while-aiming, prediction and auto-fire.
- Advanced aimbot lock selection: lock priority (Nearest, Crosshair, Weakest), an aim cone that gates candidates around the camera, and a line-of-sight check that fails open. The aimbot now runs from the plugin tick and also considers online players from the FasterMP roster.
- Esp page: online player markers with index tags, distance and health rails, plus Nova, Classic and Ghost visual styles. Nova is the house style: blush diamonds with slanted ticks.
- Online page that lists players on FasterMP-style servers, plus a server page.
- Server dump tool that copies server resources into a `2Fast-server-dump` folder.

### Changed

- Documentation and the menu no longer claim story-mode only; 2Fast targets story mode and FasterMP-style online sessions.
- The menu header wordmark now renders in Pricedown, the GTA-logo lettering, instead of hand-drawn block glyphs. The font is embedded and licensed under the Typodermic free-use terms.
- The wordmark is baked into the banner image at startup with the embedded DWrite rasterizer, so Pricedown renders even when the host lacks clip-rect support and the live typesetter is unavailable.
- The menu opens with Insert instead of F3.
- Rebranded to 2Fast: new name, wordmark, logo, `2Fast.ini` settings file and `plugins/2Fast` folder. The updater now checks the Mr2Fast/2Fast repository.
- Menu text now uses Chakra Petch for titles and prompts and Inter for rows.

## [0.4.4] - 2026-12-21

### Added

- Car lists show the game's own photo of the selected car in a card next to the menu, with its name and class. Photos are read from your game's `ttdb_ui.ttpf` while you browse, so no images ship with 2Fast. 279 of the 329 cars have one.
- Settings → Vehicle photos turns the photo card off. It is saved as `photos` in `2Fast.ini`, and Restore defaults turns it back on.
- Updater. Once per session 2Fast checks GitHub for a newer release. The next time you open the menu it asks whether to update: Update now, Later or Skip this version. Update now downloads the new `2Fast.asi`, checks its SHA-256 and swaps it in for the next game start, keeping the old one in `plugins/2Fast/backup`. Only releases built for your VISE ABI and game build are offered.
- Settings → Check for updates turns the check off. While an update is waiting, Settings also shows Update 2Fast.

### Fixed

- Menu text no longer switches to the default font after you browse a few pages. 2Fast now draws all of its text from two shared textures instead of one per label, staying well inside the overlay's limit of 16 images shared by all plugins.

## [0.4.3] - 2026-12-21

### Added

- Vehicle → Spawn vehicle spawns any of 329 cars in front of you. Browse 25 classes, search by name, pin favorites, or respawn one of your last 10 cars from Recent.
- Spawn options: Warp in, Delete previous, Unlocked & ready and Remove tracker. All four are on by default and saved in `2Fast.ini` with your favorites and recent cars.
- Vehicle → Wash vehicle.
- Pin a car with F or the left face button (Square, X).

### Changed

- The menu is now a nested page tree. Back returns to the page you came from, and deeper pages show their path above the title.
- Restore defaults also turns all spawn options back on. Favorites and recent cars stay.
- Built against the VISE 0.9.5 SDK. ABI 1.10 is unchanged.

## [0.4.2] - 2026-12-20

### Added

- The harbor header photo is built into `2Fast.asi`, so the menu shows it without any extra files. A PNG at `plugins/2Fast/banner.png` still replaces it.

### Changed

- Menu text uses Oswald for titles and prompts and Outfit for rows, the same fonts as the VISE site, drawn by 2Fast at the exact size for your resolution and scale.
- Square corners on the selection bar, toggles, key caps and scroll bar, and the VISE site's pink.

### Fixed

- Menu text looked wobbly, mostly while the panel slid in or at resolutions above 1080p. Page titles were drawn from line segments and text landed between pixels. Text and panel edges now snap to whole pixels.

## [0.4.1] - 2026-12-20

### Added

- Toggles are saved to `2Fast.ini` and turn back on when the game starts.
- Settings → Remember toggles switches saving toggles off. Restore defaults leaves your toggles alone.

### Changed

- Auto flip now triggers when the car is tilted past about 60° and nearly stopped, including on its side. Slow helicopters and idle boats are left alone.
- Redrew the row icons as one consistent outline set.

### Fixed

- Vehicle god mode let cars take damage. It now blocks dents, smoke, flat tires and explosions, and repairs anything that gets through.

## [0.4.0] - 2026-12-20

### Added

- Player toggles: God mode, Never wanted and Infinite stamina.
- Vehicle toggles: Vehicle god mode and Auto flip.
- Toggles stay active while the menu is closed, follow you when you switch characters and are undone when turned off.
- Teleport page with To waypoint, 18 landmark locations and Undo teleport. 2Fast loads the destination and finds the ground or water surface before placing you, and moves your vehicle with you. Back or F3 cancels a teleport in progress.

### Changed

- Home now lists Player, Vehicle, Teleport and World, followed by Settings, Controls and Close menu.

## [0.3.3] - 2026-12-20

### Fixed

- Menu buttons no longer trigger game actions such as the phone, jump, crouch or radio while you navigate. Only the buttons and keys the menu uses are reserved, so movement and driving still work.

## [0.3.2] - 2026-12-20

### Changed

- Movement, camera and driving stay active while the menu is open.
- Controller navigation uses the D-pad only. The sticks no longer move the selection.

### Fixed

- The heat check could get stuck. It is now faster, can be cancelled, gives up after four seconds and logs its result.

## [0.3.1] - 2026-12-20

### Added

- Clear wanted & heat also clears the red heat that lingers after a chase on GTA VI 1.0.2.1.

### Changed

- Gameplay options are grouped into Player, Vehicle and World, each with its own icon.
- About 30% fewer draw calls on Home by caching the header artwork and controller lookup.

## [0.3.0] - 2026-12-20

### Added

- Repair vehicle, Clear wanted level and Time of day with a 24-hour picker.
- Actions run in free roam only and show their result in the menu.

## [0.2.2] - 2026-12-20

### Added

- Optional photo header loaded from `plugins/2Fast/banner.png` and cropped to fit. Without it the header uses a plum gradient.

## [0.2.1] - 2026-12-20

### Changed

- Refined the heading lettering and moved the Save failed indicator.

## [0.2.0] - 2026-12-20

### Added

- Settings are saved to `2Fast.ini`: UI scale (80–125%), panel opacity (60–100%) and Restore defaults.
- Controls page listing every binding.
- Scrolling lists with a scrollbar and position counter.
- 2Fast wordmark and header artwork.
- Button prompts that follow the device you last used, with PlayStation, Xbox and Nintendo labels.
- A Save failed notice when `2Fast.ini` cannot be written. Your changes still apply for the session.

## [0.1.2] - 2026-12-20

### Added

- Native DualSense and DualSense Edge support over USB and Bluetooth, shared with the game and read only.

### Fixed

- DualSense controllers did not respond when the runner did not expose them through SDL.

## [0.1.1] - 2026-12-20

### Added

- Home and Settings pages, kept for the current session.
- Controller support through SDL3 gamepads with an XInput fallback.

## [0.1.0] - 2026-12-20

### Added

- First build as a VISE plugin (ABI 1.10) for GTA VI 1.0.2.1.
- F3 opens and closes a test overlay in the top left. 2Fast starts closed.

[Unreleased]: https://github.com/Mr2Fast/2Fast/compare/v0.6.1...HEAD
[0.6.1]: https://github.com/Mr2Fast/2Fast/compare/v0.6.0...v0.6.1
[0.6.0]: https://github.com/Mr2Fast/2Fast/compare/v0.5.1...v0.6.0
[0.5.1]: https://github.com/Mr2Fast/2Fast/compare/v0.5.0...v0.5.1
[0.5.0]: https://github.com/Mr2Fast/2Fast/compare/v0.4.4...v0.5.0
[0.4.4]: https://github.com/Mr2Fast/2Fast/releases/tag/v0.4.4
