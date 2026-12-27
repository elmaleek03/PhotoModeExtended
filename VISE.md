# Photo Mode Extended 0.4.1 — VISE capture preview

Requires the Windows x64 VISE runner (ABI 1.5+, 1.9+ recommended), offline story build 1.0.2.1. Enable VISE's overlay, keyboard, native calls and pause menu support. No separate ViceHook is required.

1. Close the game. Move `ZPhotoModeExtended.dll` and the custom `ViceHook.dll` from the previous preview out of `mods`. Restore any original loader files you backed up. Keep your existing VISE installation and other plugins.
2. Put `PhotoModeExtended.asi` in `plugins` alongside `NativeQuit.asi`. For automatic world pause, change the existing `game_tick = frame` under `[vise]` in the runner's `vise.ini` to `game_tick = fixed` and use `tick_hz = 60`. Restart the game. This setting changes scheduling for all VISE plugins. Frame mode leaves the world live because a paused game frame can prevent VISE from ticking the camera and exit controls. Restore `frame` to disable world pause.
3. In live gameplay open Pause, select **Photo Mode Extended** and back out to gameplay. Release Circle after leaving Pause. Look for **FREE CAM**. Test on foot first.
4. Exit with Circle or Backspace before changing characters, loading a save or unloading the plugin. Confirm that motion resumes and the player takes input again. If the game stops accepting camera input while paused, restart with `game_tick = frame` and report the `PhotoModeExtended` lines from `vise.log`.

DualSense: left stick moves, right stick looks, L2 lowers, R2 rises, hold L3 for precision, R3 toggles world freeze. L1/R1 switch tabs, D-pad up/down selects, left/right adjusts. Cross confirms, Square hides the panel, Triangle saves a photo. Circle exits. Lens > Field of view adjusts zoom; Camera > Roll tilts. T toggles freeze on keyboard. Unfreeze for pose transitions. Slow motion releases freeze.

WASD moves, R/F changes height, IJKL rotates, Shift slows motion. Q/E changes tabs, arrows select and adjust, Enter confirms recenter/save/load, H hides the panel. Space or Triangle captures the game window via Windows Graphics Capture. Keep it focused until the save notification. Uniform frames are rejected; see `PhotoModeExtended: WGC` in `vise.log` for status. Presets and images: `%LOCALAPPDATA%\PhotoModeExtended`. Character poses may interrupt current tasks. Expression clips and world overrides are experimental.

If missing, search `vise.log` for `PhotoModeExtended`. `pause menu status=0` is registration only. `FREE CAM rendering` means the game reported the scripted camera rendering. Share the lines from selection through confirmation, timeout or failure. Test turning in place with J/L, then strafing with A/D. The camera also reads the game's look and movement axes when no matching keyboard input is held.

Built against the VISE SDK (letilav0/VISE). Native declarations adapted from ViceHook 0.28.1 (0x000NULL/vicehook) with the native caller replaced by VISE. NativeDB by ScriptHook VI, CC BY 4.0 https://creativecommons.org/licenses/by/4.0/. Scenario IDs, weather and clip names referenced from ViceHook menu lists. See accompanying licenses.
