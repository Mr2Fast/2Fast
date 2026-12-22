# Configuration

Everything can be changed from the Settings page in game. This page documents the files behind it.

## Veyron.ini

Veyron keeps its settings in `Veyron.ini`, in the same folder as `Veyron.asi`. When VISE runs a hot-reload copy from `.vise-hot`, Veyron uses the folder above it, so the file stays in `plugins`.

```ini
[Veyron]
scale=100
opacity=95
remember_toggles=1
toggles=god_mode,auto_flip
spawn_options=warp_in,delete_previous,ready,remove_tracker
favorites=banshee,akane
recent=banshee
photos=1
updates=1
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
| `photos` | `1` or `0`. Any other value keeps photos on. | `1` |
| `updates` | `1` or `0`. `0` turns the update check off. Any other value keeps it on. | `1` |
| `skip_update` | The version you chose to skip, such as `0.5.0`, or empty. | empty |

Toggle names are `god_mode`, `never_wanted`, `infinite_stamina`, `vehicle_god_mode` and `auto_flip`. With `remember_toggles=0`, Veyron ignores `toggles` and saves it empty.

Spawn option names are `warp_in`, `delete_previous`, `ready` and `remove_tracker`. Favorites and recent use the game's model names, such as `banshee`. Unknown option or model names are skipped, so a list survives a car being renamed or removed.

The first line must be `[Veyron]`, and `scale` and `opacity` are required. The other keys are optional, so files from 0.2.x and later load as they are. If any line is invalid or unknown, Veyron ignores the whole file and starts with the defaults. It does not overwrite the file until you change a setting.

### When it saves

Veyron saves shortly after you change a setting or a toggle, when the menu closes and when the game exits. It writes a temporary file first and then replaces `Veyron.ini`, so a failed write never leaves a half-written file. If saving fails, the menu shows Save failed and keeps your changes for the current session.

## Header image

Veyron has a harbor photo built in behind the wordmark. To use your own, put a PNG at `plugins/Veyron/banner.png`. Veyron crops it to the header automatically, so a landscape image at least 960 pixels wide works best. Delete the file to go back to the built-in photo.

The image is read once when the game starts. Restart the game after replacing it.
