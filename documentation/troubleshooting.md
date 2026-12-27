# Troubleshooting

Most problems show up in `vise.log`. Every 2Fast message starts with `2Fast:`. In standalone mode the log is `2fast_selfhost.log` next to `2FastLoader.exe` instead; every message below applies to either log.

## Log messages

| Message | Meaning | What to do |
| --- | --- | --- |
| `ready, v…, ABI 1.10, GTA VI 1.0.2.1, auto-opening (Insert toggles)` | 2Fast loaded and the menu opens on its own. Insert toggles it. | Nothing. |
| `expected GTA VI build 1.0.2.1` | The game build is not supported. | Use GTA VI 1.0.2.1. |
| `incompatible host, requires VISE ABI 1.10` | The VISE version does not match. | Use VISE 0.9.5. |
| `live mode requires overlay_draw, keyboard, menu state and natives` | VISE started without a feature 2Fast needs. | Enable the VISE overlay and use a full VISE 0.9.5 install. |
| `startup failed (…)` | 2Fast could not register with VISE. | Check the 2Fast message just before it. If there is none, report it. |
| `could not save 2Fast.ini, keeping changes for this session` | The settings file could not be written. | Make sure the `plugins` folder is writable and `2Fast.ini` is not read-only. |
| `could not locate banner.png` | The plugin folder could not be resolved for a custom header image. | The built-in header is used instead. |
| `vehicle photos from …` | Car photos are read from that file. | Nothing. |
| `vehicle photos are off, ttdb_ui.ttpf was not found next to the game` | 2Fast could not find the game's picture store. | Set the `VISE_GAME_DIR` environment variable to the game folder and restart. |
| `vehicle photos are off, could not read …` | The picture store was found but could not be opened. | Verify the game files, then report it with the message. |
| `update … is available` | A newer release was found. | Press Insert to see the update page. |
| `no update available (…)` or `up to date (…)` | The update check found nothing to install. | Nothing. |
| `… needs another VISE or game build, not offered` | The latest release is for a different setup. | Update VISE or the game first, or wait for a matching release. |
| `update check failed, …` | GitHub could not be reached or answered with an error. | Check your connection. The check runs again next session. |
| `installed …, restart the game to use it` | The update is in place. | Restart the game. |
| `update … was not installed, …` | The download did not match its checksum, or `2Fast.asi` could not be replaced. | Try Update now again. Make sure `plugins` is writable and no antivirus blocks the game. |
| `some menu inputs may also trigger game actions` | 2Fast could not reserve every menu button. | Report it with your input device. |
| `DualSense HID input active` | A DualSense is being read directly. | Nothing. |
| `SDL or XInput controller active` | Another controller is in use. | Nothing. |
| `game image "…" at 0x… size 0x…: n/m probe natives executable` | Standalone found the game's own image and mapped the natives onto it. | Nothing. |
| `title image not found: natives disabled this session (inject after the game has finished starting)` | Standalone could not find the game image yet. | Inject after the game has finished starting, or restart the game. |
| `vehicle create submit found at rva 0x…: Spawn enabled` / `vehicle create submit not found: Spawn stays unavailable this session` | Whether the game's create-queue function was found, which Spawn needs. | If not found, restart the game and inject again. |
| `keyboard alive: first key down vk 0x…` | Standalone sees keyboard input. | Nothing. |
| `worker alive: … cycles, degraded=…` | The fallback worker drives the menu on its own thread while the game's threads are asleep. | Nothing; the game's threads take over once they wake. |
| `menu cycle held over … ms on thread …; force-released, a game call may have blocked` | A game call inside the menu cycle blocked for more than four seconds. The cycle was released so the menu keeps running; the blocked action may finish late or not at all. | Nothing unless it repeats. If it repeats, report it with the log. |
| `menu cycle fault #n …` followed by a backtrace | A game call inside the menu cycle faulted. It is caught and the cycle continues. The first five and every five hundredth fault are logged. | Report it with the log if the menu acts strange afterwards. |
| `unhandled exception: 0xC0000005 at … (module), thread …, read/write/execute at …` followed by a backtrace | A fault reached Windows' unhandled path. The backtrace names the call chain that reached it. | Report it with the log. A `vodka.exe` or `larp-image` frame usually means the game engine, not 2Fast. |
| `native 0x… faulted inside its handler: caught, logged once` | One game native faulted once; the log names it a single time. | Nothing. |
| `native 0x… -> rva 0x…: not in an executable section, skipped; the natives table may be stale` | A native resolved outside the game's executable sections and was skipped. | Report it with your game build. |

## Common problems

**Insert does nothing.** Check that `2Fast: ready` is in `vise.log`. Click into the game window first, since 2Fast ignores Insert when the game is not focused. Close VISE Menu, because 2Fast stays closed while it is open. Make sure no other plugin or overlay uses Insert.

**The menu closes by itself.** 2Fast closes when the game loses focus, when VISE Menu opens and when the game stops drawing frames for half a second, for example in a loading screen. Press Insert to open it again.

**The controller does not move the selection.** Use the D-pad, not the sticks. Check `vise.log` for `DualSense HID input active` or `SDL or XInput controller active` after pressing Insert. If neither appears, reconnect the controller and open the menu again.

**A gameplay option says “Free roam only”.** Finish or leave the mission first.

**The Online page says Offline.** You are in story mode, or the session native has not answered yet. Wait a second after joining a FasterMP-style server and open the page again. Other online setups that do not expose the session native will also show Offline; 2Fast logs `2Fast: online session detected` when it finds one.

**Clear wanted & heat messages.** “Stars cleared. No heat found.” means there was no lingering heat to clear. “No stars or heat found” means there was nothing to clear at all. “Heat clear unavailable” or “Heat check timed out” means the heat part could not run; heat clearing only works on GTA VI 1.0.2.1. Include the exact message if you report a problem.

**Teleport says “No ground found there”.** The destination did not finish loading in time, so 2Fast left you where you were. Try again, or set the waypoint a little to the side.

**No car photo next to the menu.** Check that Settings → Vehicle photos is on, then look for `vehicle photos` in `vise.log`. 2Fast looks for `data\ttdb\ui\ttdb_ui.ttpf` in `VISE_GAME_DIR`, up to five folders above the plugin, the game's folder, Vodka's `gameDir` and the current folder. Some cars have no photo in the game files and never show a card.

**An update broke something.** Close the game, copy the file from `plugins/2Fast/backup` over `plugins/2Fast.asi`, then choose Skip this version the next time 2Fast offers it, and report the problem.

**Settings reset to defaults.** `2Fast.ini` contained a line 2Fast could not read. See the [file format](configuration.md#2fastini).

**The game crashes a couple of minutes after the menu loads.** With every toggle on at once, FasterMP-style sessions have been seen to crash about two and a half minutes in, while the same session survived with the toggles off and with two or three toggles on at a time. The crash backtrace in the log points at the game engine, not at a 2Fast native. If your game dies, turn toggles off group by group to find the trigger, then report the `unhandled exception` block with your setup.

## Known limitations

- Toggles are not undone if VISE unloads or hot-reloads 2Fast mid-session, because game calls are only allowed on the script thread. Turn toggles off first, or restart the game.
- After a hot reload with Never wanted on, the wanted cap can stay at zero until the game restarts or you toggle Never wanted again.
- Running every toggle at once has been followed by a game crash in FasterMP-style sessions; smaller toggle sets were stable in the same sessions. See the crash note above.

## Reporting a bug

Open a [bug report](https://github.com/Mr2Fast/2Fast/issues/new?template=bug_report.yml) with your 2Fast, VISE and game versions, the input device, the steps that cause the problem and every `2Fast:` line from `vise.log`.
