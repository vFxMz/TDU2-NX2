<p align="center">
  <picture>
    <source media="(prefers-color-scheme: light)" srcset="assets/logo-light.png">
    <img src="assets/logo.png" alt="TDU2-NX2 - Experimental Switch 2 Port" width="720">
  </picture>
</p>

# TDU2-NX2

Experimental, unofficial port of **Test Drive Unlimited 2** (Xbox 360) to **Nintendo Switch 2**, made by static
recompilation. It builds on [xador19's TDU2 port](switch/port/README.md) (iPhone and PC) and on the
[ShiftGlue SDK](https://github.com/arcanite24/shiftglue-sdk), a fork of ReXGlue.

## Status

Work in progress, latest build **0.2.7**.

| Area | State | Notes |
|---|---|---|
| Boot and gameplay | ✅ Works | Tested on the console |
| Docked, 30 FPS | ✅ Mostly stable | Some drops remain, for example in the map or loading screens |
| Docked, 40-60 FPS | 🟡 Being tested  | Unstable |
| Switch button prompts | ✅ Works | Needs the `tasti` folder, not in this repository yet |
| Performance overlay (L3 + R3) | ✅ Works | |
| FSR & VRR Support | ? | |
| Controls screen texts | 🟡 Being tested | New in 0.2.7; action names only with the game in English |
| Handheld | ⬜ Not started | |
| Public release | ⬜ Not yet | |

## What the port does

- Static recompilation of the game with the port's own Vulkan native renderer, built with PGO and LTO.
- Switch button prompts: the port's own drawings are laid over the player's textures at run time.
- On the controls screen: Switch names for the bumpers and triggers, and action names moved to the right buttons
  (the action names only with the game in English).
- Performance overlay (L3 + R3): frame rate, slow frames, CPU and GPU time.

## No game files

This repository holds source code, patches and build scripts only. 
**No game data is included** with the port either. You need your own copy of Test Drive Unlimited 2 (Xbox 360) and
title update 2. The executable contains code statically recompiled from the game; the BSD 3-Clause license covers only
the port's own code, not the game's. Unofficial project, not affiliated with or endorsed by the rights holders.

## Contents

| Path | What it is |
|---|---|
| `patches/shiftglue-sdk-tdu2-switch.patch` | All changes to ShiftGlue, against commit `9677d2872622019d40ddd5ed5d17033e860c5e7b` |
| `patches/ffmpeg-config-switch.patch` | `config.h` change for ShiftGlue's `thirdparty/FFmpeg` |
| `switch/port/` | The game port (`tdu2-v4/`), from xador19's repository, with changes |
| `switch/arm/` | Cross build, link and packaging scripts, crash handler and sampler |
| `switch/compat/` | Headers missing from the console toolchain |

## Building (outline)

These steps come from one Windows PC and have **not** been tried from a clean checkout.

1. Clone ShiftGlue with its submodules into `switch/shiftglue-sdk`, check out the commit above, apply both patches.
2. Follow `switch/port/BUILDING.md` and `docs/WINDOWS.md` there to generate the code from your own game and build the
   PC version in `switch/port/tdu2-v4/out/build/win-amd64-release` (the console build takes its file list from it).
3. Install devkitPro (devkitA64 and the Switch 2 libraries, `libounce`) in `C:/devkitPro`.
4. In `switch/arm`: `python build_arm.py`, `python link_arm.py`, `python package.py NN-name`. `NN` is the build number: set
   the matching version (27 is 0.2.7) in `switch/port/tdu2-v4/src/tdu2_version.h` before building. `package.py`
   expects your own `icona.jpg` in that folder.

## Options on the console

`args.txt` in `/switch/TDU2-NX2/` takes one `--name=value` per line, for example
`--tdu2_fps_limit=30`, or `--tdu2_quality_distance=0.8` (draw distance at 80%). Diagnostics are off unless `env.txt` asks for them: `TDU2_STUTTER_MS=40`
records slow frames, `TDU2_SAMPLER=1` samples the busiest threads.

### Button prompts

`--texture_replacement_dirs=/switch/TDU2-NX2/tasti` turns on the Switch button drawings and the controls screen texts.
The folder holds `.ovl` files (only the port's own drawings, no game textures). They are not in this repository yet.

## AI disclosure

AI-assisted development tools have been used in this project for implementation, debugging, refactoring, testing and documentation, both upstream in Emerald 3DS and in this Switch 2 port, which was developed with Claude Code. Changes to the port are tried on a real console by the maintainer, although not every feature has been tested.

## License

BSD 3-Clause, see [LICENSE](LICENSE); third-party parts keep their own licenses, listed in
[NOTICE-upstream.md](NOTICE-upstream.md). Test Drive Unlimited is a trademark of its owner. This project is not
affiliated with or endorsed by Atari, Eden Games, Nintendo, Microsoft or anyone else who owns the game or the console.
