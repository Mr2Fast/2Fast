# Configuration

Everything can be changed from the Settings page in game. This page documents the files behind it.

## 2Fast.ini

2Fast keeps its settings in `2Fast.ini`, in the same folder as `2Fast.asi`. When VISE runs a hot-reload copy from `.vise-hot`, 2Fast uses the folder above it, so the file stays in `plugins`. In standalone mode the file sits next to `2FastLoader.exe` and `2Fast.dll`.

```ini
[2Fast]
scale=100
opacity=95
remember_toggles=1
toggles=god_mode,auto_flip
spawn_options=warp_in,delete_previous,ready,remove_tracker
favorites=banshee,akane
recent=banshee
photos=0
updates=0
online_scan=0
keys=2D,26,28,25,27,0D,08,46
skip_update=
```

| Key | Values | Default |
| --- | --- | --- |
| `scale` | 80 to 125, a multiple of 5 | 100 |
| `opacity` | 60 to 100, a multiple of 5 | 95 |
| `remember_toggles` | `1` or `0` | `1` |
| `toggles` | Comma-separated toggle names, or empty | empty |
| `spawn_options` | Comma-separated spawn option names, or empty | all four |
| `favorites` | Comma-separated model names, up to 50 | empty |
| `recent` | Comma-separated model names, newest first, up to 10 | empty |
| `photos` | `1` or `0`. Unknown values keep the default. | `0` |
| `updates` | `1` or `0`. Unknown values keep the default. | `0` |
| `online_scan` | `1` or `0`. Unknown values keep the default. | `0` |
| `keys` | Eight comma-separated virtual-key hex codes: open, up, down, left, right, select, back, pin. Unknown entries keep the defaults. | `2D,26,28,25,27,0D,08,46` |
| `skip_update` | The version you chose to skip, such as `0.5.0`, or empty. | empty |

Toggle names are `god_mode`, `never_wanted`, `infinite_stamina`, `vehicle_god_mode`, `auto_flip`, `no_ragdoll`, `infinite_ammo`, `fast_run` and `explosive_ammo`. With `remember_toggles=0`, 2Fast ignores `toggles` and saves it empty.

Spawn option names are `warp_in`, `delete_previous`, `ready` and `remove_tracker`. Favorites and recent use the game's model names, such as `banshee`. Unknown option or model names are skipped, so a list survives a car being renamed or removed.

The first line must be `[2Fast]`, and `scale` and `opacity` are required. The other keys are optional, so files from 0.2.x and later load as they are. If any line is invalid or unknown, 2Fast ignores the whole file and starts with the defaults. It does not overwrite the file until you change a setting.

### When it saves

2Fast saves shortly after you change a setting or a toggle, when the menu closes and when the game exits. It writes a temporary file first and then replaces `2Fast.ini`, so a failed write never leaves a half-written file. If saving fails, the menu shows Save failed and keeps your changes for the current session.

## Header image

2Fast has a harbor photo built in behind the wordmark. To use your own, put a PNG at `plugins/2Fast/banner.png`. 2Fast crops it to the header automatically, so a landscape image at least 960 pixels wide works best. Delete the file to go back to the built-in photo.

The image is read once when the game starts. Restart the game after replacing it.
