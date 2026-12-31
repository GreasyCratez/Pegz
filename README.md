# Pegz

![Pegz](docs/screenshots/pegz.png)

A peg game for standalone MPCs, as an **app** (an Akai "Launcher"): it has its own picture in the MPC's menu and is not in the instrument list.
Shoot a chrome ball, light all 20 pink targets with 10 balls. Every hit plays the next note of the scale, in key with the music. A milk crate at the bottom gives the ball back.
20 levels in 5 worlds, some with pegs that move. 4 powers to choose from: Split, Blast, Long aim, Fireball.

Opening it closes the MPC software, and unsaved work is lost: that is how Akai's app format works. "Back to the MPC" starts it again, and so does a crash.
Needs MPC OS 3.11 or later with Launchers on. Not for the MPC Sample.

**State (0.1.1, 2026-12-29):** 0.1.0 is the version that ran on an MPC Key 61 (MPC OS 3.11.0.12). 0.1.1 only starts quieter
(music and effects at 3 of 10, and a louder saved setting is turned down to 3 once); 0.1.1 itself has not run on a device. Not tried on a 64-bit MPC.

## Install

1. Download `Pegz-0.1.1-MPC.zip` from the release and unzip it.
2. Copy the folder `Launchers` to the top of a USB stick or SD card, and put that in the MPC. (Is there a `Launchers` folder
   already? Put `Pegz` in it.)
3. On the MPC: Preferences > Enhancements > Enable Enhancements. Launchers must be on.
4. **Save your project first**: opening the app closes the MPC software.
5. Open the menu, go to the last page, touch "Pegz (save first)". To stop: **Back to the MPC** in the main menu.

## Controls
Aim: finger, Q-Link, wheel, or pads 1 / 3 (hold). Shoot: big pad on the screen, pads 4 / 8; hold for faster. Pad 6 middle, 2 faster, 16 pause. All can be changed in Settings > Controls.

## Build and test
    bash tools/art/all.sh         # Blender: build/art
    python tools/pack.py          # assets/art.bin
    python tools/music.py         # all music and effects, made from nothing
    python tools/build.py         # build/Launchers/Pegz and dist/Pegz-<version>-MPC.zip
    python tools/build_web.py     # build/web/Pegz.html, the same game in a browser
    python tests/look.py          # a player that looks ahead plays all 20 levels; pictures of every page in build/shots
    python3 tests/run.py          # Linux or WSL: a pretend Key 61, address and thread checkers, crashes

`src/levels.h` the boards, `src/game.h` the rules, `src/app.h` pages and drawing. `panel.h`, `sound.h`, `main.cpp`, `canvas.h`, `pack.h`, `audio.h` come from Stackz.

The app folder is expected at `<sdk>/plugins/Pegz` of the MPC plugin SDK; elsewhere, set `MPC_SDK`.

## Changes

- 0.1.1: music and effects start at 3 of 10.
- 0.1.0: 20 levels in 5 worlds, 4 powers.

## Contact

Found a bug? Open an issue here with the app version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, (c) 2026 GreasyCratez. Art, levels and music are our own. `stb_image.h` is public domain. Fonts: Archivo Black, Barlow (OFL). Independent project, not affiliated with inMusic or Akai.
