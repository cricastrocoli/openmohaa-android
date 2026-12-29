# OpenMoHAA Android

English · **[Português (Brasil)](README.pt-BR.md)**

**Medal of Honor: Allied Assault** on Android, for handhelds with physical controls, on the
free [OpenMoHAA](https://github.com/openmoh/openmohaa) engine. It comes with its own
launcher, which installs the game straight from the GOG installer, on the device itself: no
computer needed.

> 🎮 **Got a Steam Deck?** There's an edition made for it, with gyro aiming, the trackpads,
> the back buttons and Add to Steam: **[OpenMoHAA Steam Deck](https://github.com/cricastrocoli/openmohaa-steamdeck)**.

![The launcher's home page](docs/screenshots/en-home.jpg)

> The game's files are **not** included. You need your own copy of the original game
> (for example [Medal of Honor: Allied Assault War Chest on GOG](https://www.gog.com/en/game/medal_of_honor_allied_assault_war_chest)).

## Highlights

🆕 marks what's new in 2.6.

- 🆕 **The game's menus with the D-pad**: it goes from button to button, through the lists and
  along the sliders. The sticks still move the pointer.
- 🆕 **Save your touch layout to a file** and load it back, on this device or another one.
- 🆕 **Mods with files of the same name** no longer overwrite each other.
- **Much faster** (2.5): each frame takes less than half the processor work it did. On a Retroid
  Pocket 6 with Very high graphics, the Omaha landing went from 82 to 120 FPS, the screen's
  limit, with the same picture.
- **Settings menu inside the game** (2.5): pause and press Y (or tap **Settings**) to change the
  frame rate, aim, gyro, rumble and more without leaving the mission.
- **Object detail distance** (2.5): trees, sandbags, soldiers and other models can keep their
  detailed versions 2 or 4 times farther away.
- **Crouch, walk and lean buttons light up** (2.5) while they're on, and a tapped lean no longer ends
  when you move.
- **Steam Deck** (2.4): there's now a Steam Deck edition, with gyro aiming, the trackpad as a
  mouse, the back buttons and Add to Steam:
  [OpenMoHAA Steam Deck](https://github.com/cricastrocoli/openmohaa-steamdeck).
- **Quick save and quick load buttons** (2.4): give them any button on the Controls page,
  including the extra **C** and **Z** buttons of the Retroid Pocket 6 and Pocket Nova.
- **Gyro only while a button is held** (2.4; LT, say, to aim down the sights), or always.
- **Rumble on the mounted and truck machine guns** (2.4), and smoother gyro aiming.
- **Rumble** (2.3): the controller rumbles when you fire, get hit or something explodes nearby
  (with touch controls, the device does). Light, strong or off.
- **More touch buttons** (2.3): walk, holster, drop the weapon and WEAPON 6 (heavy weapons, such
  as the bazooka); and **Duplicate** in the layout editor, for a second fire button on the
  other side, say.
- **Mods made of several .pk3 files** (2.3), from one .zip, are one mod: switched on and off
  and removed together.
- **Touch controls your way**: move and resize every button, and set how visible they
  are, in a layout editor. A new default layout keeps the lower right free for turning the
  view, and the stick stays in one place (2.2.1; it can follow your thumb instead).
- **More touch buttons** (2.2.2): WEAPON 1 to 5 to pick a weapon directly (optional),
  scores and the console. Buttons can also be just buttons, for playing with more fingers.
  2.2.3: hide the buttons you don't use, lean left and right, and move every button.
- **Brightness** with a live preview, on a scene from your own saved games. Dark levels
  now really get brighter: shadows too, not just the textures.
- **Memory card**: move the game to the SD card, and back.
- **Sliders in the game's menus** work by touch: hold and drag.
- **Touch aim acceleration** can be turned off.
- **Game files you can reach**: the app's files show up as "OpenMoHAA" in Android's Files
  app, and you can move them to an OpenMoHAA folder on the internal storage, where any file
  manager reaches them (Android 11 and later hide Android/data).
- **Iron sight mods look right**: the weapon is no longer cut off when you aim.
- **Online and LAN multiplayer**: browse the internet servers (over 200 listed), join a
  match, or host one on your local network for another device.
- **Aim assist** (campaign only, optional): the crosshair slows down and follows an enemy
  when it passes over one, with a light nudge toward the chest. You still do the aiming. On the truck's machine gun it
  holds on more strongly, at short range; fixed machine guns get none.
- **Gyro aiming**: turn or tilt the device to aim. On by default when there's no
  controller.
- **Aspect ratio**: widescreen, **menus in 4:3** (menus and videos unstretched, play in
  widescreen) or 4:3, like the original on a CRT.
- **Graphics presets** (low to very high), a **bigger HUD** for small screens and a
  **scanline filter**.
- **Export saved games** to carry them to another device or a PC.
- **On-screen keyboard** in the game (Select + Start, or a button with touch controls), for
  player names, server addresses and the console.
- **Install straight from the GOG installer, on the device.** Download the Windows installer
  (the `setup_….exe` and its `.bin` files), pick them in the launcher, done: the app extracts
  the game by itself. On a Retroid Pocket 6 this takes about **70 seconds** for all three
  games (2.7 GB).
- **Up to 120 FPS** on 120 Hz screens.
- **Touch controls** for phones without a controller, **remappable buttons**, refined analog
  aiming, **mods and translations**, and the M1 Garand that **reloads at any time**
  (optional).
- Allied Assault, Spearhead and Breakthrough in one app, all three tested, on 16:9 and 4:3
  screens.

<p>
  <img src="docs/screenshots/game-1.jpg" width="32%" alt="M1 Garand at night">
  <img src="docs/screenshots/game-2.jpg" width="32%" alt="MP40 outside a fortified base">
  <img src="docs/screenshots/game-3.jpg" width="32%" alt="Cutscene in a jeep">
</p>

*Running on a Retroid Pocket 6 (with the Brazilian Portuguese translation mod).*

<p>
  <img src="docs/screenshots/nova.jpg" width="49%" alt="A mission on the 4:3 screen of a Retroid Pocket Nova">
  <img src="docs/screenshots/scanlines.jpg" width="49%" alt="A mission with the light scanline filter">
</p>

*Left: on a Retroid Pocket Nova (4:3). Right: the light scanline filter.*

## Multiplayer

The game's own multiplayer menus work: **Join Internet Game** lists the servers from the
community master servers (the original GameSpy ones are long gone), and **Join LAN Game**
finds matches on your network. To host one, use **Start Game** in the multiplayer room and
leave **Dedicated server** unticked (a dedicated server has no player, so on a handheld the
screen just stops).

<p>
  <img src="docs/screenshots/online-servers.jpg" width="49%" alt="The internet server list">
  <img src="docs/screenshots/online-match.jpg" width="49%" alt="An online match">
</p>
<p>
  <img src="docs/screenshots/online-lan-rp6.jpg" width="49%" alt="A LAN match seen on a Retroid Pocket 6">
  <img src="docs/screenshots/online-lan-nova.jpg" width="49%" alt="The same LAN match seen on a Retroid Pocket Nova">
</p>

*A LAN match between a Retroid Pocket 6 (left) and a Retroid Pocket Nova (right).*

Aim assist never works in multiplayer.

## New in this port

Everything below was made for this Android version:

### Launcher

- Home page with the chosen campaign, a summary of the settings and a background picture from
  a mission briefing, taken from your own game files.
- Fully usable with a controller (D-pad, A, B, LB / RB), and by touch.
- English and Brazilian Portuguese, following the device's language.
- Credits when the game starts.
- Updates from inside the app (from 1.2.1 on): when a new version is out, the home page says
  so; a tap shows what's new in it, and **Update** downloads it and Android asks you to
  confirm the update (the first time, also to let the app install updates). Your game files, saves and settings stay. It checks this
  project's GitHub release page at most once a day; nothing about you or your device is sent.

### Game files

![Game files](docs/screenshots/en-files.jpg)

- **GOG installer** (`setup_….exe` + `.bin`): extracted on the device with
  [innoextract](https://constexpr.org/innoextract/). Only the game's data folders (`main`,
  `mainta`, `maintt`) are taken. The app checks the free space first and tells you if a part
  of the installer is missing.
- The folder of an installed game (copied from a PC, for example).
- A `.zip` of the game's folder (or of its `main` folder).
- Importing again skips what is already there, so an interrupted import picks up where it
  stopped.
- **Import saved games** from a PC or another device: the `.sav` files (with their `.ssv`
  and `.tga`), or a `.zip` of the `save` folder. A zip's `main`, `mainta` or `maintt` folders
  send each save to the right game. This device's saves are never written over: one that's
  already here is skipped, and one whose name is taken here (each device numbers its saves the
  same way) comes in under the next free number.
- **Export saved games**: every campaign's saves in one `.zip`, saved where you choose. It
  imports on another device, or unpacks into OpenMoHAA's folder on a PC.
- **Move the game files**: they're in the app's folder (Android/data) by default. They can
  go to:
  - `OpenMoHAA` on the internal storage, where any file manager reaches them and they stay if
    the app is uninstalled. This asks for access to all files (the app only uses its
    OpenMoHAA folder).
  - the **memory card** (the app's folder on it; no permission needed). The app checks
    there's room first. If the card is taken out, the launcher says so instead of offering to
    import the game again, and picks the card up again as soon as it's back.

  You can move them back the same way.
- **Open the files in Android's Files app**: the game, mods, configs and saves are listed
  under "OpenMoHAA" in its side menu, wherever they are, to copy, edit or delete.

![Moving the game files: internal storage or memory card](docs/screenshots/en-move.jpg)

### Settings

![Settings](docs/screenshots/en-settings.jpg)

| Option | Values |
|---|---|
| Game | Allied Assault, Spearhead, Breakthrough (the installed ones) |
| **Video** | |
| Resolution | Native, or 900, 720 or 540 lines (the width follows the screen's shape) |
| Aspect ratio | Widescreen, **menus in 4:3**, 4:3 (4:3 screens start on 4:3) |
| Graphics quality | Custom (the game's menus), low, medium, **high**, very high |
| Brightness | 80% to 200% (**100%**), with a preview |
| Frame rate | 30, **60** (default), 90, **120**, unlimited |
| HUD size | 100%, **125%** (default), 150% |
| Scanline filter | **Off**, light, medium, strong |
| **Gameplay** | |
| Aim assist | On / **off** (campaign only) |
| Aim speed | 50% to 150% |
| Gyro aiming | **Automatic** (medium without a controller, off with one), off, low, medium, high |
| Invert vertical aim | On / off |
| Reload the rifle at any time | On / **off** (default) |

- **Aim speed feels the same on any screen shape**: the game shows more to the sides on
  wider screens, so the turn rate is adjusted for the picture's aspect ratio (16:9 being the
  reference).
- **Graphics presets** set texture detail and filtering, level of detail, shadows,
  effects, decals and smoke. Very high is the best the game can look. A new install starts on High (the game's defaults); if you
  already played, Custom keeps what you set in the game's own menus.
- **Object detail distance** sets how far away models switch to their simpler versions: the
  game's own distance (the default), 2 or 4 times farther. Farther draws more, so it costs
  more on weaker devices.
- **Brightness** has its own page: a scene from your saved games (the game keeps a
  picture with each save; the darkest comes first) brightens or darkens as you slide, the way
  the game will look. Tap the picture or use LB / RB for another scene. On Android the game
  used to brighten only the textures, so shadows stayed black; now the lighting gets
  brighter too, as it does on a PC.

![The brightness page](docs/screenshots/en-brightness.jpg)

- **Menus in 4:3**: the game's menus and videos were drawn for 4:3 and stretched on wide
  screens; this draws them in a 4:3 area with black sides, and play stays widescreen.

![The main menu in 4:3 on a widescreen Retroid Pocket 6](docs/screenshots/menus-43.jpg)

### Controls

![Controls](docs/screenshots/en-controls.jpg)

Defaults (every button can be changed on the **Controls** page):

| Button | Action |
|---|---|
| Left stick | Move |
| Right stick | Aim / look |
| RT | Fire |
| LT | Secondary fire / aim |
| A | Jump |
| B | Use (doors, mounted guns) |
| X | Reload |
| Y | Binoculars / item |
| LB / RB | Previous / next weapon |
| L3 | Crouch (press once to crouch, again to stand) |
| R3 | Walk (on / off) |
| D-pad ↑ | Grenade |
| D-pad ↓ | Holster weapon |
| D-pad ← / → | Lean left / right |
| Start | Menu |
| Select | Objectives |
| Select + LB / Select + RB | Quick save / quick load |
| Your choice (none by default) | Quick save / quick load, on their own buttons |
| Select + Start | On-screen keyboard (open / close) |
| Android Back button | Menu |

Crouch and walk are **toggles** rather than held, which is easier on a handheld. **Lean**
is held, as on a PC; the **Lean** option on the Controls page makes it a toggle too (a press
leans, the next stands straight, and you can move while leaning), for the controller and the touch buttons.
Allied Assault has no leaning in its campaign, as on a PC (only in multiplayer); turn on
**Lean in the Allied Assault campaign** on the Controls page to lean there too. In Spearhead
and Breakthrough you lean only while standing still.

**Quick save** and **quick load** are on the Controls page too, with no button to start
with: give them any button, such as the extra **C** and **Z** buttons of the Retroid Pocket 6
(at the back) and Pocket Nova (on top).

**Gyro aiming on**: always, or only while a controller button is held (LT, RT, LB, RB, L3,
R3, C or Z). The button keeps its own action too: with LT, the gyro aims while you aim down the
sights.

**Rumble** (Controls page): **Light** (default), **Strong** or **Off**. The controller rumbles
when you fire (rockets hardest, machine guns lightly, mounted and truck guns too), get hit (more for a harder hit) or
something explodes nearby. With touch controls, the device rumbles instead. The PC game has no
rumble.

In the game's menus the sticks move the pointer, **A** clicks, **B** / **Start** go back and
the D-pad goes from button to button (and through lists and sliders). To pick from a list that
opens, **A** opens it, the D-pad moves, **A** picks and **B** closes it. After a level loads, the pointer is already on the
**Continue** button.

### Mods and translations

![Mods](docs/screenshots/en-mods.jpg)

- Import `.pk3` files, a `.zip` holding `.pk3` files, or a `.zip` of a mod's loose files
  (`global/`, `textures/`, `sound/`…). Zips laid out as `MyMod/main/…` work too: the launcher
  sorts the folders out, and each expansion's part (`mainta/`, `maintt/`) goes to the right
  game.
- Switch each mod on and off (A) or remove it (Y). A mod made of several `.pk3` files,
  imported from one `.zip`, is listed once and switched and removed as a whole.
- A `.zip` Android can't open (some use Deflate64 compression) gets a message saying so:
  extract it on a computer and import its `.pk3` files instead.
- Mods load over the game's files, in alphabetical order.

### Fixes in the game

- Brightness also brightens the levels' lighting (shadows stayed black before).
- Pressing next or previous weapon again during a weapon switch goes one weapon further,
  instead of picking the same one again (in the campaign and on servers running this port).
- Sliders in the game's menus can be dragged by touch.
- The weapon in your hands is drawn from closer to the eye than the rest of the world, so
  mods that hold it close (iron sights) no longer have it cut off.
- Online play: the server browser no longer crashes the game, and it lists servers again.
- Switching a mod off really turns it off (the engine kept loading switched-off files).
- The HUD on 4:3 screens is the same size as on 16:9 ones.
- Saving: when the game can't save (no space, for example), it says so, instead of showing
  "Game saved" anyway.
- The game's message boxes are larger and readable on small screens.

## Touch controls

![On-screen touch controls in a mission, with the weapon buttons and the optional ones shown](docs/screenshots/touch.jpg)

For playing on a phone without a controller. By default (**Automatic**) the on-screen controls
show only while no controller is connected: plug one in or pair it, even mid-game, and they
go away. Change it on the **Controls** page: Automatic, **Always** or **Never** (the screen
ignores touches, so a stray touch does nothing).

- **Move:** a stick fixed at the lower left (move or resize it in the layout editor). With
  **Fixed stick** off (Controls page), it appears wherever your thumb lands on the left part of
  the screen instead.
- **Aim:** drag anywhere on the right part, including from the buttons (with **Buttons
  also aim** off, on the Controls page, the buttons are only buttons: for claw grips). Slow drags are
  precise; fast swipes turn faster, for quick turns (**Touch aim acceleration** on the
  Controls page turns that off). With **gyro aiming**, turning the phone fine-tunes the aim.
- **Buttons:** fire and aim (held), reload, jump, crouch, use, weapon (which also picks
  the grenade), item, menu and scores (held, like Tab on a PC). By default they're up
  the right side, leaving the lower right free for turning the view. Quick taps in a row
  all count, so the weapon button can skip through several weapons. Optional (show them in
  the layout editor): **walk** (on / off, as R3 on a controller), **holster** (for the
  missions where you show your papers) and **drop** the weapon (multiplayer).
- **Weapon buttons** (optional, Controls page): WEAPON 1 to WEAPON 6 at the top pick the
  pistol, rifle, submachine gun, machine gun, grenade or heavy weapon (bazooka) directly, like
  the 1 to 6 keys on a PC.
  Fire, aim and jump act as soon as they are touched; the others act on a tap, and a drag
  that starts on them turns the view instead.
- **Keyboard:** the button at the left edge opens Android's keyboard (it moves clear of a
  front camera in the screen). The **>_** button above it opens the game's console, with the
  keyboard to type in it.
- **Menus:** tap what you want, as on any app (also with a controller connected, unless
  touch is set to Never). Hold and drag to move sliders. Without a controller, the
  launcher's pages have a back button.
- **Layout editor** (Controls → Edit the touch controls): drag a button or the stick to
  move it, pinch it or use − / + to resize it (60% to 200%), and set how visible the controls
  are (50% to 300%). **Hide** any button you don't use (faded buttons in the editor are
  hidden: pick one and tap **Show**), including the keyboard and console buttons, which can be
  moved too. **Lean left** and **lean right** buttons are there, right of the stick, hidden until you show them (the pair comes together).
  Walk, holster and drop are there too, hidden to start with. **Duplicate** adds a second
  one of the picked button (fire on both sides, say), up to four; **Remove** takes a copy away.
  Drag the editor's panel by its title to reach what's under it. Default puts everything back.
- **Save the layout to a file** and **Load a saved layout** (below the editor's button) keep a
  copy of your layout, or take it to another device.

![The touch controls' layout editor, duplicating the fire button](docs/screenshots/en-layout.jpg)

A controller is still the best way to play: aiming with a stick is more precise.

![Typing a player name with Android's keyboard](docs/screenshots/keyboard.jpg)

## Requirements

- Android 8.0 or newer, 64-bit (arm64).
- A controller (built into the device, USB or Bluetooth) is recommended; on phones without
  one, the touch controls work.
- The original game files: the **GOG** version (War Chest, with both expansions) is the one
  tested.
- Free space: about 2.7 GB for the game and its expansions. To install from the GOG
  installer, the installer (about 2.5 GB) must be on the device while it installs; it can be
  deleted afterwards.

**Tested on** (all with the default graphics quality, High):

| Device | Chip | Result |
|---|---|---|
| Retroid Pocket 6 | Snapdragon 8 Gen 2 (QCS8550) | Native resolution (1080p), 120 FPS |
| Retroid Pocket Nova | Snapdragon 8 Gen 2 (QCS8550) | Native resolution (1280×960, 4:3), 120 FPS |
| Retroid Pocket 5 | Snapdragon 865 | Native resolution (1080p), steady 60 FPS |
| Samsung Galaxy S23 (Android 16) | Snapdragon 8 Gen 2 | Native resolution, 120 FPS; installed from the GOG installer in about 2 minutes |
| Anbernic RG55G1 | Snapdragon G1 Gen 2 | Native resolution (1080p), steady 60 FPS (tested by Joel Lima) |
| Mangmi AIR X | Snapdragon 662 | Native resolution (1080p), 60 FPS (tested by Joel Lima) |

The RG55G1 and the AIR X have entry-level chips, so the game doesn't need a high-end device. Other devices
with similar chips should work. Reports are welcome in [Issues](../../issues).

## Installing

1. Download the latest `OpenMoHAA-Android-….apk` from [Releases](../../releases) and install it.
2. From your GOG account, download the **Windows** installer of *Medal of Honor: Allied
   Assault War Chest*: the `setup_medal_of_honor_….exe` and the `….bin` files. Keep them all
   in the same folder on the device (for example `Download`).
3. Open the app, go to **Game files → Import from files** and select **the `.exe` and all the
   `.bin` files** (touch and hold the first one to select several).
4. Wait for the bar to fill up, then press **Play**.

If you already have the game installed on a PC, you can also copy its folder (or a `.zip` of
it) to the device and use **Import from a folder** or **Import from files**.

> Android's folder picker doesn't let apps use the root of `Download` or of the storage (the
> "Use this folder" button doesn't show). Use a subfolder, such as `Download/MOHAA`, or select
> the files instead.

## Known issues

- Multiplayer has been tested on public servers, in a match hosted on a device and in LAN
  matches between two devices.

## Building from source

You need: the Android SDK with NDK 27.2.12479018 and CMake 3.31.6, JDK 17, `flex` and `bison`
(on macOS: `brew install flex bison`).

```bash
./scripts/fetch-sources.sh
```

```bash
cd android && ./gradlew assembleRelease
```

The APK lands in `android/app/build/outputs/apk/release/`. innoextract comes prebuilt in
`android/app/src/main/jniLibs/`; to build it again, run `native/build-innoextract.sh`.

The engine changes are on the
[`rp6-android`](https://github.com/cricastrocoli/openmohaa/tree/rp6-android) branch of the
OpenMoHAA fork.

## Credits

Android port by **cricastrocoli**, developed with the help of generative AI: **Claude**
(Anthropic) for the development, **DeepSeek** for reviewing the plan and the code.

This project only exists thanks to:

- **[OpenMoHAA](https://github.com/openmoh/openmohaa)**, by the OpenMoHAA team: the free
  engine that recreates Medal of Honor: Allied Assault.
- **[emileb](https://github.com/emileb/openmohaa)**: OpenMoHAA's Android changes, and the gl4es
  fork used here.
- **id Software** and **[ioquake3](https://ioquake3.org/)**: the Quake III Arena engine
  OpenMoHAA builds on.
- **[SDL](https://www.libsdl.org/)**, **[OpenAL Soft](https://openal-soft.org/)** and
  **[gl4es](https://github.com/ptitSeb/gl4es)** (ptitSeb): video, input, audio and OpenGL on
  Android.
- **[innoextract](https://constexpr.org/innoextract/)** by Daniel Scharrer, with Boost, bzip2
  and xz: the GOG installer import.
- zlib, libjpeg (Independent JPEG Group), libogg and libvorbis (Xiph.Org), libmad and Recast
  Navigation.

Details and licenses in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

📺 The project on YouTube: [youtube.com/@cricas](https://www.youtube.com/@cricas)

## License

GNU General Public License, version 2 ([LICENSE](LICENSE)), like OpenMoHAA.

*Medal of Honor* is a trademark of Electronic Arts Inc. This project is not affiliated with or
endorsed by Electronic Arts and includes none of the game's files.
