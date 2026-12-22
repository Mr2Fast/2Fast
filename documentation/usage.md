# Using the menu

Veyron starts closed. Press **F3** in story mode to open it in the top-left corner. The world keeps running while the menu is open, and you can still walk, look around and drive.

## Controls

| Action | Keyboard | Controller |
| --- | --- | --- |
| Open or close | F3 | Use F3 |
| Move the selection | Up, Down | D-pad up, down |
| Change a value | Left, Right | D-pad left, right |
| Select | Enter | Bottom face button (Cross, A) |
| Back, or close on Home | Backspace | Right face button (Circle, B) |
| Pin a car to Favorites | F | Left face button (Square, X) |

On Nintendo-style controllers Select is B, Back is A and Pin is Y, matching the button positions. Holding a direction repeats it. Select and Back act once per press.

While the menu is open, Veyron reserves the keys and buttons above so they do not also open the phone, jump, crouch or change the radio. F and the left face button are only reserved on car lists, so on other pages F still gets you into a car. Movement, camera, steering, throttle and brakes keep working.

The menu closes when you press F3, press Back on Home, pick Close menu, switch away from the game window or open VISE Menu.

### Controllers

Veyron reads DualSense and DualSense Edge controllers directly over USB or Bluetooth, without taking them away from the game. Other controllers work through the runner's SDL3 gamepads, with XInput as a fallback. The button prompts in the footer follow the device you used last.

## Pages

Home lists Player, Vehicle, Teleport and World. Scroll down for Settings, Controls and Close menu. Back returns to the page you came from with the same row selected. Deeper pages show the path above the title, for example VEHICLE › SPAWN › BROWSE BY CLASS.

Gameplay options only work in free roam. During a mission they show “Free roam only”.

### Player

| Option | What it does |
| --- | --- |
| Clear wanted & heat | Removes your wanted stars, then clears the red heat that lingers after a chase. A progress bar shows while it searches, for up to four seconds. Heat clearing is specific to GTA VI 1.0.2.1. |
| God mode | Toggle. You take no damage. |
| Never wanted | Toggle. Police never give you stars, and active stars clear within a second. Turning it off restores the normal wanted cap. |
| Infinite stamina | Toggle. Sprint and swim without running out of stamina. |

### Vehicle

| Option | What it does |
| --- | --- |
| Spawn vehicle | Opens the spawner, described below. |
| Repair vehicle | Fixes the body, engine and tires of the vehicle you are in. On foot it says “Enter a vehicle first”. |
| Wash vehicle | Removes all dirt from the vehicle you are in. |
| Vehicle god mode | Toggle. The vehicle you are in takes no dents, smoke, flat tires or explosions. A vehicle you leave goes back to normal. |
| Auto flip | Toggle. When your car is tilted past about 60° and has nearly stopped for a second, Veyron sets it back on its wheels. Cars that are still rolling are left alone. |

#### Spawn vehicle

| Option | What it does |
| --- | --- |
| Search | Type part of a name to find a car. Matches at the start of a name come first. Backspace erases a letter, and on an empty search it goes back. Search needs a keyboard. |
| Favorites | Cars you pinned, up to 50. |
| Recent | The last 10 cars you spawned, newest first. |
| Browse by class | 329 cars in 25 classes, such as Super, Sports and Off-road. Left and Right jump four cars at a time. |
| Spawn options | Four toggles that apply to every spawn, all on by default. |

Select a car to spawn it in front of you, a little further ahead when you are driving. A bar shows while the model loads. Press Pin on any car to add it to Favorites or remove it, and a star marks pinned cars.

When a car is selected, a card next to the menu shows the game's photo of it with its name and class. The photo appears a moment after you stop on a car, so scrolling stays smooth. Cars without a photo in the game files show no card. Settings → Vehicle photos turns the card off.

| Spawn option | What it does |
| --- | --- |
| Warp in | Puts you in the driver's seat. |
| Delete previous | Removes the last car Veyron spawned, unless you are sitting in it. |
| Unlocked & ready | Unlocks the doors, removes the need for keys and starts the engine. |
| Remove tracker | Takes the tracker off the car. |

### Teleport

| Option | What it does |
| --- | --- |
| To waypoint | Teleports to your map waypoint. Without one it says “Set a map waypoint first”. |
| Location | Use Left and Right to pick one of 18 places, then Select to go there. |
| Undo teleport | Returns you to where you were before the last teleport, facing the same way. Use it again to go back. |

Veyron loads the destination and looks for the ground or water surface before it moves you. If you are in a vehicle, the vehicle comes with you. If no ground is found in time you stay where you are and see “No ground found there”. Landmarks fall back to a preset height instead. Press Back or F3 while “Teleporting” shows to cancel.

The 18 locations are Vice City Coast, Eastern Metro, Urban Overpass, Vice City North, Vice City South, East Bay, Downtown Tower, West Central, Vice Keys, Vice Keys North, Keys Waterfront, South Coast, Southern Beach, Grassrivers, Ambrosia, NW Highlands, Port Gellhorn and Mount Kalaga.

### World

| Option | What it does |
| --- | --- |
| Time of day | Use Left and Right to pick an hour, then Select to set it. Time keeps running afterwards. |

### Settings

| Option | What it does |
| --- | --- |
| UI scale | 80% to 125% in steps of 5. Left and Right stop at the limits. Select steps up and wraps around. |
| Panel opacity | 60% to 100% in steps of 5, with the same controls. |
| Remember toggles | When on, your toggles are saved and turn back on the next time the game starts. |
| Vehicle photos | Shows the game's photo of the selected car next to the menu. |
| Check for updates | Looks for a new Veyron on GitHub once per session. See [Updates](#updates). |
| Restore defaults | Sets 100% scale, 95% opacity, Remember toggles, Vehicle photos, Check for updates and all spawn options on, and forgets a skipped version. Your toggles, favorites and recent cars stay as they are. |

While an update is waiting, Update Veyron appears at the top of Settings and opens the update page.

### Updates

With Check for updates on, Veyron asks GitHub for its latest release a few seconds after the game starts. If there is a newer version made for your VISE and game build, the next time you press F3 the Update available page opens on top of Home.

| Option | What it does |
| --- | --- |
| Update now | Downloads the new `Veyron.asi`, checks it against the release's SHA-256 and puts it in place. The new version runs from your next game start. Back cancels the download. |
| Later | Closes the page. Veyron asks again the next time you play. |
| Skip this version | Veyron stays quiet until an even newer version is out. You can still update from Settings. |

Your current `Veyron.asi` is kept in `plugins/Veyron/backup`. The check sends one request to GitHub per session, plus the download if you choose Update now. Nothing else leaves your PC.

Changes save automatically. See [configuration](configuration.md) for the file format.

### Controls

Lists every binding for the device you are using.

## Toggles

Toggles stay active while the menu is closed. They follow you when you switch characters, and each one is fully undone when you turn it off. With Remember toggles on, they turn back on as soon as you load into the game, without opening the menu.
