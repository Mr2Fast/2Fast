# Installing 2Fast

2Fast ships two ways: a single plugin file, `2Fast.asi`, loaded by VISE, and a standalone mode where `2FastLoader.exe` injects `2Fast.dll` into a running game with no VISE host. Both work in story mode and in FasterMP-style online sessions.

## Requirements

| | Supported |
| --- | --- |
| System | Windows 10 or 11, x64 |
| Game | GTA VI 1.0.2.1 |
| Plugin host | VISE 0.9.5 (ABI 1.10) with the overlay enabled |
| Tested runner | Vodka |
| Input | Keyboard, DualSense, DualSense Edge, SDL3 and XInput controllers |

2Fast checks the game build when it loads. On any other build it stays inactive and writes `2Fast: expected GTA VI build 1.0.2.1` to `vise.log`.

2Fast opens the menu on its own as soon as it loads, and Insert toggles it shut and open again, so make sure nothing else in your setup uses Insert.

## Install

1. Download `2Fast-<version>-windows-x64.zip` from the [latest release](https://github.com/Mr2Fast/2Fast/releases/latest).
2. Close the game.
3. Extract the zip and copy `2Fast.asi` into the `plugins` folder that VISE loads plugins from. That is the folder that already holds other `.asi` plugins such as `vise-menu.asi`.
4. Start the game and load story mode, or join an online session.
5. The menu opens on its own in the top-left corner. Insert toggles it shut and open again.

`vise.log` should contain a line like `2Fast: ready, v0.6.1, ABI 1.10, GTA VI 1.0.2.1, auto-opening (Insert toggles)`.

### Standalone, without VISE

With a source build, keep `2Fast.dll` and `2FastLoader.exe` in the same folder. With the game already running, run the loader to inject mid-game:

```powershell
.\2FastLoader.exe            # inject, then tail the plugin log live
.\2FastLoader.exe inject     # inject and exit once confirmed
.\2FastLoader.exe eject      # unload the injected DLL
.\2FastLoader.exe --help     # all modes, including injecting by pid or name
```

The loader reports `injected` only after the plugin writes a fresh boot line to `2fast_selfhost.log` next to the DLL, so a successful run also means the menu is up. In watch mode it keeps streaming that log until you close it.

Release builds ship `2FastLoader.exe` with the plugin embedded: download it and run it with the game already running. No build, no VISE and no separate DLL are needed.

### Check the download

Each release lists SHA-256 hashes in its notes and in `SHA256SUMS.txt`. In PowerShell:

```powershell
Get-FileHash .\2Fast-<version>-windows-x64.zip -Algorithm SHA256
```

The hash must match the one in the release.

## Files 2Fast uses

| File | Purpose |
| --- | --- |
| `plugins/2Fast.asi` | The plugin |
| `plugins/2Fast.ini` | Your settings and saved toggles, written after your first change |
| `plugins/2Fast/banner.png` | Optional header image, see [configuration](https://github.com/Mr2Fast/2Fast/blob/main/documentation/configuration.md#header-image) |
| `plugins/2Fast/backup/` | The previous `2Fast.asi`, kept by the updater |
| `plugins/2Fast/update/` | A download in progress, removed when it finishes |

Standalone mode writes `2Fast.ini` and `2fast_selfhost.log` next to `2FastLoader.exe` instead, and nothing else.

## Update

With Check for updates turned on in Settings, 2Fast asks GitHub for the latest release once per session, and the Update available page offers the update the next time the menu is open. Choose Update now and restart the game when it says it is installed. See [usage](https://github.com/Mr2Fast/2Fast/blob/main/documentation/usage.md#updates).

To update by hand, close the game and replace `plugins/2Fast.asi` with the new file. Keep `2Fast.ini`: newer versions read settings files from older versions.

To go back after an update, close the game and copy the file from `plugins/2Fast/backup` over `plugins/2Fast.asi`.

## Remove

Close the game and delete `plugins/2Fast.asi`. To remove everything, also delete `plugins/2Fast.ini` and the `plugins/2Fast` folder.

## Next steps

- [Using the menu](https://github.com/Mr2Fast/2Fast/blob/main/documentation/usage.md)
- [Configuration](https://github.com/Mr2Fast/2Fast/blob/main/documentation/configuration.md)
- [Troubleshooting](https://github.com/Mr2Fast/2Fast/blob/main/documentation/troubleshooting.md)
