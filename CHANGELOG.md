# Changelog

The version shown in the game counts the builds: Build 0.3.5 is the 35th.

## Build 0.3.5
- Controls screens show the Switch labels as soon as they are first opened.

## Build 0.3.4
- The Switch button drawings are inside the `.nro`; the `tasti` folder and `texture_replacement_dirs` are no longer
  used. A drawing with the same name in `/switch/TDU2-NX2/prompts/` replaces the built-in one.
- Driving and avatar controls laid out for the Switch buttons: gear down and car reset on B, confirm on A.

## Build 0.3.3
- Project logo at the top of the performance overlay.

## Build 0.3.2
- A short notice at start says which profile was loaded.
- L3 + R3 open the overlay without the game receiving either click.

## Build 0.3.1
- Docked and handheld profiles built in and chosen automatically; `args-docked.txt` and `args-handheld.txt`.
- Much lighter on the GPU: fewer image copies and the tiled scene drawn in one pass.

## Build 0.3.0
- Optional GPU time per pass in the log.
- The console's keyboard when the game asks for a name (not tested yet).
- Hooks for the object draw distance, inactive by default.

## Build 0.2.9
- 1080p output with FSR 1.

## Build 0.2.8
- Controls screen texts no longer cut off.

## Build 0.2.7
- Driving controls: action names moved to the right Switch buttons.

## Build 0.2.6
- Switch names for bumpers and triggers on the controls screen.

## Build 0.2.5
- Switch button prompts; new profile-guided build; smaller overlay.

## Build 0.2.4
- New two-column performance overlay.

## Build 0.2.3
- Fixed the free-roam stutters caused by waiting for the GPU when reading images back.

## Build 0.2.2 and 0.2.1
- Profile-guided optimisation, slow-frame recording, version number in the game and homebrew menu.
