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

> [!WARNING]
> This port is **experimental**. Reaching the current performance already took a lot of optimisation work, and we do
> not know yet how much further it can go, Expect bugs, frame drops and possible crashes.

> [!NOTE]
> In our tests, the game has not shown any major problem, and we have not had soft or hard crashes in our own runs.
> Most of the stuttering has been solved. It may still happen during loading screens, cutscene scene changes, and when
> opening or closing the map, but it should not currently affect gameplay.
> It may also happen during the first gameplay sessions, because of shader compilation.

## Key features

- 🎮 **Made for Switch 2**: static recompilation with a native Vulkan renderer, not an emulator.
- 🖥️ **Docked and handheld profiles**, picked automatically at start: 1080p with FSR 1 docked, 720p handheld.
- ⚡ **30 FPS target**, mostly stable, after heavy GPU and CPU optimisation (PGO + LTO).
- 🅰️ **Switch button prompts and control screens**, built in.
- 📊 **Performance overlay** on L3 + R3.

## Screenshots

<p align="center">
  <img src="assets/screenshots/1-title.jpg" alt="Title screen" width="100%"><br>
  <sub><b>Title screen.</b> Performance overlay opens with L3 + R3.</sub>
</p>

<table>
  <tr>
    <td width="50%"><img src="assets/screenshots/2-house.jpg" alt="House interior"></td>
    <td width="50%"><img src="assets/screenshots/3-garage.jpg" alt="Garage"></td>
  </tr>
  <tr>
    <td width="50%"><img src="assets/screenshots/4-map.jpg" alt="Map"></td>
    <td width="50%"><img src="assets/screenshots/5-controls.jpg" alt="Driving controls"></td>
  </tr>
  <tr>
    <td width="50%"><img src="assets/screenshots/6-british-cars.jpg" alt="British Cars dealership"></td>
    <td width="50%"><img src="assets/screenshots/7-ferrari.jpg" alt="Ferrari dealership"></td>
  </tr>
</table>

## Status

Work in progress, latest **Build 0.3.5** (see [CHANGELOG.md](CHANGELOG.md)).



| Area | State | Notes |
|---|---|---|
| Boot and gameplay | ✅ Works | Tested on the console |
| Docked, 30 FPS | ✅ Mostly stable | 1080p output; drops at crowded race starts and in loading screens |
| Handheld, 30 FPS | ✅ Mostly stable | 720p |
| Docked, Unlocked 40-60 FPS | 🟡 Investigating  | Unstable |
| Automatic docked / handheld profile | ✅ Works | Chosen when the game starts |
| Switch button prompts | ✅ Works | Built into the `.nro`, nothing to copy |
| Performance overlay (L3 + R3) | ✅ Works | |
| FSR & VRR Support | 🟡 Partly | FSR 1 works when docked; VRR not tested |
| Controls screen texts | ✅ Works | Action names only with the game in English (at the moment) |
| System keyboard for in-game names | 🟡 Untested | |
| Online features | ⬜ Not available | Online emulation is a work in progress |
| Public release | ⬜ Not yet | |

## What the port does

- Fewer image copies on the GPU (resolves written straight into textures, the tiled scene drawn in one pass).
- A short notification at the start of the game says which profile was loaded.
- On the controls screen: Switch names for the bumpers and triggers, and action names moved to the right buttons
  (the action names only with the game in English at the moment).
- The performance overlay shows frame rate, slow frames, CPU and GPU time.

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

## Installing (recommended)

1. Make the game folder with the [web builder](https://vfxmz.github.io/TDU2-NX2-Web-Builder/) from your own disc and
   title update 2.

   Builder Source Repo: https://github.com/vFxMz/TDU2-NX2-Web-Builder
   
2. Download `TDU2-NX2.nro` from [Releases](https://github.com/vFxMz/TDU2-NX2/releases) and put it in
   `switch/TDU2-NX2/` on the SD card.
3. Start the homebrew menu by holding R while opening a game, then start TDU2-NX2.

## Folder on the SD card

```text
switch/
└─ TDU2-NX2/
   ├─ TDU2-NX2.nro      the program (from Releases)
   ├─ game/             made by the web builder
   │  ├─ Default.xex, Default.xexp
   │  ├─ TestDrive2_DLL.xex, TestDrive2_DLL.xexp
   │  ├─ bigfile0.big … bigfile2.map
   │  └─ …              the rest of the disc
   └─ user/             saves, made by the game
```

## Building from source (outline)

These steps come from one Windows PC and have **not** been tried from a clean checkout. The scripts in `switch/arm`
expect the repository folders under `C:/TDU2-NX`.

1. Clone ShiftGlue with its submodules into `switch/shiftglue-sdk`, check out the commit above, apply both patches.
2. Follow `switch/port/BUILDING.md` and `docs/WINDOWS.md` there to generate the code from your own game and build the
   PC version in `switch/port/tdu2-v4/out/build/win-amd64-release` (the console build takes its file list from it).
3. Install devkitPro (devkitA64 and the Switch 2 libraries, `libounce`) in `C:/devkitPro`.
4. In `switch/arm`: `python build_arm.py`, `python link_arm.py`, `python package.py NN-name`. `NN` is the build number:
   set the matching version (`NN` 35 is Build 0.3.5) in `switch/port/tdu2-v4/src/tdu2_version.h` before building.
   `package.py` expects your own `icona.jpg` in that folder.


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

The Switch button drawings are built into the `.nro`: there is nothing to copy and no setting to add.

To try your own drawing without rebuilding, put a `.ovl` file in `/switch/TDU2-NX2/prompts` and restart the game.
A file there replaces the built-in one with the same name.

## AI disclosure

AI-assisted development tools have been used in this project for implementation, debugging, refactoring, testing and documentation; the port was developed with Claude Code. Changes to the port are tried on a real console by the maintainer, although not every feature has been tested.

## License

BSD 3-Clause, see [LICENSE](LICENSE); third-party parts keep their own licenses, listed in
[NOTICE-upstream.md](NOTICE-upstream.md). Test Drive Unlimited is a trademark of its owner. This project is not
affiliated with or endorsed by Atari, Eden Games, Nintendo, Microsoft or anyone else who owns the game or the console.
