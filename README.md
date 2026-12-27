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

Work in progress, latest **Build 0.3.3** (see [CHANGELOG.md](CHANGELOG.md)).

| Area | State | Notes |
|---|---|---|
| Boot and gameplay | ✅ Works | Tested on the console |
| Docked, 30 FPS | ✅ Mostly stable | 1080p output; drops at crowded race starts and in loading screens |
| Handheld, 30 FPS | ✅ Mostly stable | 720p |
| Docked, 40-60 FPS | 🟡 Being tested  | Unstable |
| Automatic docked / handheld profile | ✅ Works | Chosen when the game starts |
| Switch button prompts | ✅ Works | Needs the `tasti` folder, not in this repository yet |
| Performance overlay (L3 + R3) | ✅ Works | |
| FSR & VRR Support | 🟡 Partly | FSR 1 works when docked; VRR not tested |
| Controls screen texts | ✅ Works | Action names only with the game in English |
| System keyboard for in-game names | 🟡 Untested | |
| Online features | ⬜ Not available | |
| Public release | ⬜ Not yet | |

## What the port does

- Static recompilation of the game with the port's own Vulkan native renderer, built with PGO and LTO.
- Two built-in settings profiles, docked (1080p with FSR 1) and handheld (720p), with a short notification at start of the game.
- Fewer image copies on the GPU (resolves written straight into textures, the tiled scene drawn in one pass).
- Switch button prompts: the port's own drawings are laid over the player's textures at run time.
- On the controls screen: Switch names for the bumpers and triggers, and action names moved to the right buttons
  (the action names only with the game in English [at the moment]).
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

WEB BUILDER (Recommended)

W.I.P

OR

These steps come from one Windows PC and have **not** been tried from a clean checkout.

1. Clone ShiftGlue with its submodules into `switch/shiftglue-sdk`, check out the commit above, apply both patches.
2. Follow `switch/port/BUILDING.md` and `docs/WINDOWS.md` there to generate the code from your own game and build the
   PC version in `switch/port/tdu2-v4/out/build/win-amd64-release` (the console build takes its file list from it).
3. Install devkitPro (devkitA64 and the Switch 2 libraries, `libounce`) in `C:/devkitPro`.
4. In `switch/arm`: `python build_arm.py`, `python link_arm.py`, `python package.py NN-name`. `NN` is the build number: set
   the matching version (`NN` 33 is Build 0.3.3) in `switch/port/tdu2-v4/src/tdu2_version.h` before building. `package.py`
   expects your own `icona.jpg` in that folder.



## Options on the console

The console's mode picks a profile when the game starts:

| | Docked | Handheld |
|---|---|---|
| Output | 1080p, FSR 1 | 720p |
| Draw distance (`--tdu2_quality_distance`) | 0.8 | 0.7 |
| Shadow distance (`--tdu2_quality_shadow_distance`) | 0.8 | 0.7 |
| Ground detail (`--tdu2_quality_ground_count`) | full | 0.8 |
| MSAA single sample (`--tdu2_msaa_single_sample`) | off | on |
| Reflection faces per frame (`--native_v2_reflection_faces`) | 2 | 1 |

Both use a 30 fps cap. Changing the dock while the game runs does not change the profile until the next start.

Optional files in `/switch/TDU2-NX2/`, one `--name=value` per line, override the profile; the later file wins:
`args.txt` (both modes), then `args-docked.txt` or `args-handheld.txt`. Lines not starting with `--` are ignored.

Diagnostics are off unless asked for. In `env.txt`: `TDU2_STUTTER_MS=40` records slow frames, `TDU2_SAMPLER=1`
samples the busiest threads. In an `args` file, `--tdu2_native_gpu_profile=true` logs GPU time per pass.

### Button prompts

The Switch button drawings and the controls screen texts are on by default and read from `/switch/TDU2-NX2/tasti`.
The folder holds `.ovl` files (only the port's own drawings, no game textures). They are not in this repository yet.

## AI disclosure

AI-assisted development tools have been used in this project for implementation, debugging, refactoring, testing and documentation, which was developed with Claude Code. Changes to the port are tried on a real console by the maintainer, although not every feature has been tested.

## License

BSD 3-Clause, see [LICENSE](LICENSE); third-party parts keep their own licenses, listed in
[NOTICE-upstream.md](NOTICE-upstream.md). Test Drive Unlimited is a trademark of its owner. This project is not
affiliated with or endorsed by Atari, Eden Games, Nintendo, Microsoft or anyone else who owns the game or the console.
