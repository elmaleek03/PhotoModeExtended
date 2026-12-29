# What is known about the game and this mod

For whoever changes the code next. User documentation is in [README.md](README.md) and [NATIVE.md](NATIVE.md).

All addresses are RVAs in `game_scarlett_master.exe`, build **1.0.2.1** (COFF timestamp 1794606036, preferred base 0x140000000).
Tags: **[game]** seen working in the game, **[offline]** shown by the tests or by reading the executable, **[open]** not known.

## Rules

* Work inside the stock Photo Mode. No separate camera or menu (`photo.cpp` was that; it is retired).
* Never let time run inside Photo Mode. Holding the pause flags down (0.8.0 to 0.8.2) hung or crashed the game **[game]**.
* Before hooking a function, check that no supported runner replaces it (see below). A runner may compare a function's first bytes and refuse to start.
* Never hook the script lock `0x4B40` in the main mod: VISE checks its bytes at startup.
* `native_photo.cpp` and `native-test.cpp` are shared by Windows and Linux. Keep `GAME_CALL` on every function the game calls or that we call in it.

## What the mod changes

| RVA | What it is | How |
| --- | --- | --- |
| `0xABD500` | Camera rig collision, shared with gameplay cameras | VISE hook |
| `0x4B913E0` | Photo-only collision sweep | VISE hook |
| `0x32237E0` | Reads the framing block | VISE hook |
| `0x3222D50` | Orbit photo camera, final update | VISE hook |
| `0x3220C70` | Rotate-only photo camera (first person), update | VISE hook |
| `0xC3F3E0` | Resolves a text label | VISE hook |
| `0x2361430` | Per-frame light update | VISE hook |
| `0x2361BE0` | Adds a managed light | VISE hook |
| `0x45070E0` | Native `_SET_PHOTO_MODE_FILTER_SETTINGS` | VISE hook |
| `0x7A4150` | Pad update | **Windows: pointer at `0x65F1CD0`**. Linux: PengVIn detour |

If one of them fails, all are undone and the mod does nothing.

## Suspect Native and the pad update (fixed in 0.9.4)

**Symptom.** The game does not start. Suspect's log: `the game cannot start: the program has other code at +7a4150 than the input is made for`.

**Cause.** Read in the source of Suspect Native 3.1.0. `suspect-pc/src/start.rs` calls `mods::load_mods()` first and `suspect_input::install()` later.
`suspect-input/src/engine.rs` compares the first bytes of ten functions, then replaces them. Up to 0.9.3 this mod had VISE write a jump at `0x7A4150`, one of the ten.

**Fix.** The function's code is left alone. It has no direct callers: the only reference in the executable is slot 2 (`+0x10`) of the pad's
vtable `0x65F1CC0`, at `0x65F1CD0` **[offline]**. The mod swaps that pointer. `padOriginal` is the address `0x7A4150` itself, so it runs the game's function
or Suspect's replacement, whichever is there, and load order does not matter. Suspect fills the same pad fields the mod reads.
Suspect swaps a slot of the same table itself, `0x65F1CF0`; the two do not meet.

If the slot does not hold the stock address, the mod logs it and changes nothing. On unload the pointer is put back; if another mod has replaced it since, the plugin stays loaded.

**Functions Suspect's input replaces, never to be hooked:** `0x59257E0`, `0x2211010`, `0x2990A0`, `0x6AECE0`, `0x7A4150`, `0x5398D0`, `0x298EE0`, `0x43A0F00`, `0x43A1C30`, `0x43A16F0`,
and the call at `0x43A0EC4`. It also redirects the calls at `0x3220CD3` (inside a camera function we hook, well past our bytes) and `0x420A142`.
None of the mod's other nine hooks matches an address in Suspect's source. The test compares the bytes Suspect checks and simulates both load orders **[offline]**.
Starting the game under Suspect with 0.9.4 is **[open]**. High-res photos under Suspect are **[open]** too.

The Linux version still detours `0x7A4150`: PengVIn manages detours of several mods itself.

## Pad

One object per player. The game merges all controllers into it once per input frame.

| Offset | Content |
| --- | --- |
| `+0x2C` | Player index |
| `+0x30` / `+0x34` | Buttons held / the frame before |
| `+0x38`, `+0x40` | Left and right stick, processed |
| `+0x48` | One float per button; 0 is L2, 1 is R2 |
| `+0x45C` | Connected |
| `+0x498` | Raw sticks: lx, -ly, rx, -ry |
| `+0x4A8` | Raw button mask |

Buttons: 2 L1, 3 R1, 4 Triangle, 5 Circle, 6 Cross, 7 Square, 8 Share, 9 L3, 10 R3, 11 Options, 12 to 15 D-pad up, right, down, left.
SDL and XInput do not see the pad in every runner, so all input comes from here **[game]**.

## Cameras

* Photo director: pointer at `0x98C14C8`. Active camera `+0x2D0`, flags `+0x434` to `+0x436`.
* Orbit camera: type `0x12FB39D9`, vtable `0x63D96D0`. Rotate-only: type `0x7FCBDB51`, vtable `0x63D95C0`.
* Frame handed to the renderer: right `+0x20`, front `+0x30`, up `+0x40`, position `+0x50`, field of view `+0x70` (degrees, taken as vertical). Front is `+0x30`, not `+0x40` **[game]**.
* Orbit camera: field of view `+0x4970`, collision object `+0x5C10`, last position `+0x6F50`, heading `+0x6F60`, blocked `+0x6F70`.
* World positions are packed: a local vector plus a 32 m tile in two shorts.
* Framing block: director `+0x390` now, `+0x3B0` target. Eight floats, 0 to 1: pan, tilt, aperture, distance, field of view, roll, focus distance, unknown.
  Limits from `+0x3D0`: aperture, field of view (`+0x3D8`), roll (`+0x3E0`), focus in metres (`+0x3E8`), arm.
* `0x45070E0` receives a pointer to the script's own copy of those eight floats. Read-back native: `0x4500BB0`.

## Lights

* Manager pointer at `0xA02D000`: count `+0x24`, array `+0x28`, stride 0x90. Per light: free `+0x7F`, changed `+0x80` and `+0x81`.
* `GET_ENTITY_HEADING` returns radians: 0 is north, +pi/2 is west.
* Only the script calls `0x2361BE0`. Loaded lights enter the stock list when the player picks an Empty Slot. Whether that works in the game, and whether the sliders redraw at once, is **[open]**.

## Time and blur

* Photo Mode holds time with the user pause plus one counted request of type 1 **[game]**. User pause set and clear: `0x2226A50`, `0x2226A60`. Menu request: `0x2226A70`, `0x2226A80`. Frame timer: `0x22264D0`.
* VISE ticks do not run while Photo Mode is open, so `invoke_native` cannot be used there. Work is done from the camera and light hooks. Log lines written meanwhile appear when they run again.

## High-res photos

* Zoomed parts are taken by turning the camera basis and narrowing the field of view, captured with Windows Graphics Capture and joined (`hires.h`, `window_shot.h`). 2X and 4X work **[game]**.
* Lens blur grows as a part is zoomed in, so parts use the sharpest lens setting found.
* The capture DLLs stay loaded on purpose (`keepLoaded`): unloading them crashes a moment after the photo.
* The game's own Save Photo is capped at 1920 x 1080 (`0x2627EB0`).

## Stock menu

* The tab strip and button bar are built by a script, not found in the executable. The extra tab is therefore an overlay.
* Label keys are joaat of the lower-case English text for single words. "Zoom" is `21A6F373`. The bar still says Zoom in free camera **[open]**.

## Linux (PengVIn)

A native PengVIn mod in `linux/`, not a VISE plugin; `pengvin_host.cpp` stands in for VISE. Not yet confirmed in the game **[open]**.
PengVIn changes the orbit camera after this mod when its Third-Person FOV rows are not on Title default, so photo parts may then not fit.

## Tests

`build-native.cmd` maps the real executable at its preferred base and runs the game's own camera, pad, menu and light code. It never starts the game.
Three processes run side by side (main, `photo`, `menu`). `release.ps1 -Check` adds the Linux build, before the Windows tests.

The mod takes Photo Mode as closed after 400 ms without a camera frame. The photo test draws a picture between two frames, so that drawing has to be fast:
it is in `test-scene.cpp`, compiled with loose maths, and nothing else gets those flags. The test prints the longest time between two frames
and stops with "This PC is too busy to test" at 400 ms. Usual values are below 100 ms.

Windows 11 takes precise timers away from programs with a hidden window; the test asks to keep them. A failed Windows run ends with "What failed:";
the full output is in `native-build\main-out.txt` and `native-build\part-*\out.txt`.

GitHub only compiles and runs the photo joining test (`COMPILE_ONLY`). The other tests need the game executable, which must never be uploaded.
