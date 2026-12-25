# Using the menu

2Fast opens the menu on its own as soon as the mod loads in story mode or an online session, in the top-left corner. Insert toggles it shut and open again. The world keeps running while the menu is open, and you can still walk, look around and drive.

## Controls

| Action | Keyboard | Controller |
| --- | --- | --- |
| Open or close | Insert | Use Insert |
| Move the selection | Up, Down | D-pad up, down |
| Change a value | Left, Right | D-pad left, right |
| Select | Enter | Bottom face button (Cross, A) |
| Back, or close on Home | Backspace | Right face button (Circle, B) |
| Pin a car to Favorites | F | Left face button (Square, X) |

On Nintendo-style controllers Select is B, Back is A and Pin is Y, matching the button positions. Holding a direction repeats it. Select and Back act once per press.

While the menu is open, 2Fast reserves the keys and buttons above so they do not also open the phone, jump, crouch or change the radio. F and the left face button are only reserved on car lists, so on other pages F still gets you into a car. Movement, camera, steering, throttle and brakes keep working.

The menu closes when you press Insert, press Back on Home, pick Close menu, switch away from the game window or open VISE Menu.

### Controllers

2Fast reads DualSense and DualSense Edge controllers directly over USB or Bluetooth, without taking them away from the game. Other controllers work through the runner's SDL3 gamepads, with XInput as a fallback. The button prompts in the footer follow the device you used last.

## Pages

Home lists Player, Vehicle, Loadout, Teleport, World, Online, Aim and Esp. Scroll down for Server files, Settings, Controls and Close menu. Back returns to the page you came from with the same row selected. Deeper pages show the path above the title, for example VEHICLE › SPAWN › BROWSE BY CLASS.

Gameplay options only work in free roam. During a mission they show “Free roam only”.

### Player

| Option | What it does |
| --- | --- |
| Clear wanted & heat | Removes your wanted stars, then clears the red heat that lingers after a chase. A progress bar shows while it searches, for up to four seconds. Heat clearing is specific to GTA VI 1.0.2.1. |
| God mode | Toggle. You take no damage. |
| Never wanted | Toggle. Police never give you stars, and active stars clear within a second. Turning it off restores the normal wanted cap. |
| Infinite stamina | Toggle. Sprint and swim without running out of stamina. |
| Heal | Fills health and armour back up. |
| No ragdoll | Toggle. Get knocked down without flopping over. |
| Fast run | Toggle. Move faster than normal. |
| Infinite ammo | Toggle. Shooting never spends ammo. |
| Explosive ammo | Toggle. Bullets detonate whatever they hit. |

### Vehicle

| Option | What it does |
| --- | --- |
| Spawn vehicle | Opens the spawner, described below. |
| Repair vehicle | Fixes the body, engine and tires of the vehicle you are in. On foot it says “Enter a vehicle first”. |
| Wash vehicle | Removes all dirt from the vehicle you are in. |
| Vehicle god mode | Toggle. The vehicle you are in takes no dents, smoke, flat tires or explosions. A vehicle you leave goes back to normal. |
| Auto flip | Toggle. When your car is tilted past about 60° and has nearly stopped for a second, 2Fast sets it back on its wheels. Cars that are still rolling are left alone. |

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
| Delete previous | Removes the last car 2Fast spawned, unless you are sitting in it. |
| Unlocked & ready | Unlocks the doors, removes the need for keys and starts the engine. |
| Remove tracker | Takes the tracker off the car. |

### Loadout

Weapons and Items each open a list of groups. Pick a group to see its entries, or use Give all at the top of a group to hand yourself everything in it at once.

| Option | What it does |
| --- | --- |
| Weapons | Every weapon group in the game, each with a Give all row. |
| Items | Every item group, each with a Give all row. |

### Teleport

| Option | What it does |
| --- | --- |
| To waypoint | Teleports to your map waypoint. Without one it says “Set a map waypoint first”. |
| Place category | Use Left and Right to pick one of 12 categories, then Select to choose a place inside it. |
| Place | Use Left and Right to pick one of the places in the chosen category, then Select to go there. |
| Undo teleport | Returns you to where you were before the last teleport, facing the same way. Use it again to go back. |

2Fast loads the destination and looks for the ground or water surface before it moves you. If you are in a vehicle, the vehicle comes with you. If no ground is found in time you stay where you are and see “No ground found there”. Landmarks fall back to a preset height instead. Press Back or Insert while “Teleporting” shows to cancel.

The 450 places are grouped into 12 categories: Landmarks (32), Gun stores (25), Food and drink (40), Shops and services (40), Sport and stunts (55), Collectibles (80), Money spots (54), Travel (28), Unique spots (19), Easter eggs (9), Operations (28) and Style (40).

### World

| Option | What it does |
| --- | --- |
| Time of day | Use Left and Right to pick an hour, then Select to set it. Time keeps running afterwards. |
| Weather | Use Left and Right to pick one of seven weather types — Sun, Hail, Rain, Snow, Fog, Thunder and Wind — then Select to set it. |
| Freeze time | Holds the clock where it stands; select again to release it. |

### Online

Works in FasterMP-style online sessions and in story mode. Home shows live session status next to Online, and the Online page lists the roster.

| Option | What it does |
| --- | --- |
| Session status | Story mode shows Offline. A signed-in session shows how many players are online. |
| Player #N | Teleports to online player N. The note shows their coordinates. |

ESP markers and the aimbot use the same roster, so online players get markers and lock-on in both modes.

### Aim

| Option | What it does |
| --- | --- |
| Aimbot | Toggle. Every tick it picks a candidate, gates it and steers the camera onto it. |
| Aim bone | Head, Chest or Pelvis. Where the aimbot points. |
| Aim range | 5 to 200 metres in steps of 5. How far it will lock on. |
| Smoothness | 0 snaps instantly, 100 is very smooth. |
| Target filter | Everyone, Enemies or Players only. Who it is allowed to lock onto. |
| Only while aiming | Only steer the camera while you are aiming. |
| Prediction | Lead moving targets by their velocity. |
| Auto-fire | Fire at the locked target. |
| Lock priority | Nearest, Crosshair or Weakest. Which candidate wins the lock. |
| Aim cone | 10° to 90° in steps of 5. Only lock targets inside this cone around the camera. |
| Line of sight | Only lock targets you can actually see. If the probe cannot run, the aimbot fails open. |

The aimbot considers the closest ped and every online player in range, using the same roster the Online page shows. It runs whether the menu is open or closed.

### Esp

| Option | What it does |
| --- | --- |
| Esp | Toggle. Draws online players over the game, with the menu closed or open. |
| Player markers | Show markers for online players. |
| Index tags | Show P# tags above each marker. FasterMP has no name natives, so players are tagged by slot. |
| Distance | Show metres under each marker. |
| Health rail | Show a health rail beside each marker. |
| Style | Nova, Classic or Ghost. Nova is the house style: blush diamonds with slanted ticks and a health rail. Classic draws plain boxes with a ground line. Ghost draws faint dots only. |

### Settings

| Option | What it does |
| --- | --- |
| UI scale | 80% to 125% in steps of 5. Left and Right stop at the limits. Select steps up and wraps around. |
| Panel opacity | 60% to 100% in steps of 5, with the same controls. |
| Remember toggles | When on, your toggles are saved and turn back on the next time the game starts. |
| Vehicle photos | Shows the game's photo of the selected car next to the menu. Off by default. |
| Check for updates | Looks for a new 2Fast on GitHub once per session. Off by default. See [Updates](#updates). |
| Online players | Watches the online player pool once a second while online. Off by default; it is the first thing to turn back on when chasing an online-session freeze. |
| Restore defaults | Resets scale to 100% and opacity to 95%, keeps Remember toggles on, turns Vehicle photos, Check for updates and Online players off, restores the default spawn options, keys, aim and ESP settings, and forgets a skipped version. Your toggles, favorites and recent cars stay as they are. |

While an update is waiting, Update 2Fast appears at the top of Settings and opens the update page.

### Updates

With Check for updates turned on in Settings, 2Fast asks GitHub for its latest release a few seconds after the game starts. If there is a newer version made for your VISE and game build, the Update available page opens on top of Home.

| Option | What it does |
| --- | --- |
| Update now | Downloads the new `2Fast.asi`, checks it against the release's SHA-256 and puts it in place. The new version runs from your next game start. Back cancels the download. |
| Later | Closes the page. 2Fast asks again the next time you play. |
| Skip this version | 2Fast stays quiet until an even newer version is out. You can still update from Settings. |

Your current `2Fast.asi` is kept in `plugins/2Fast/backup`. The check sends one request to GitHub per session, plus the download if you choose Update now. Nothing else leaves your PC.

Changes save automatically. See [configuration](configuration.md) for the file format.

### Controls

Lists every binding for the device you are using. Select a binding, then press any key to capture it as the new key; Back cancels the capture. Changes save to `2Fast.ini` automatically.

## Toggles

Toggles stay active while the menu is closed. They follow you when you switch characters, and each one is fully undone when you turn it off. With Remember toggles on, they turn back on as soon as you load into the game, without opening the menu.
