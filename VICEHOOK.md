# Photo Mode Extended — menu preview 2

Windows x64, offline story gameplay, build 1.0.2.1. Close the game and back up your current ViceHook.dll outside the mods directory. Copy both DLLs into the same enabled VODKA mods folder. Keep the Z prefix for alphabetical load order. Use only one copy of ViceHook. The bundled ViceHook is a modified 0.28.1 build for ordered menu placement. Stock 0.28.1 places plugin entries after Settings. To roll back, remove this pair and restore the original runtime.

Select **Photo Mode Extended** under **Photo Mode** in the pause menu, then back out to gameplay. If the runtime cannot identify the Photo Mode anchor, look after Settings. Backspace or controller B exits the camera. There is no activation hotkey. Close the stock camera and other camera mods first. The world stays live. Start on foot away from traffic and scripted sequences.

| Input | Action |
|---|---|
| WASD, R/F | Fly, rise/descend. No mod distance limit or collision sweep. Streaming still has limits. |
| I/K, J/L | Pitch, yaw. Hold Shift for fine movement and rotation. |
| Q/E | Previous/next panel |
| Up/down, left/right | Select a row, change its value |
| Enter | Recenter to entry view, save or recall selected camera slot |
| H | Toggle panel |
| Space | Request a lossless PNG of the presented frame without the ViceHook overlay |

Keyboard first. D-pad, A and B also navigate, confirm and close. Other pad inputs can still affect gameplay.

* Camera: speed, roll, near clip, recenter. Lens: 5–150° requested FOV, focus distance, motion blur. The engine may clamp values. Focus may have no visible effect without active depth of field. No aperture control yet.
* Character: visibility, facing, scenario poses and experimental selfie expressions. Use poses on foot; they may replace your current activity. The mod cannot resume a replaced task. Clips can depend on the character and may play once.
* World: time in 10-minute steps, clock hold, weather and 5% slow motion. Clock hold is not simulation freeze. On normal exit edited time and weather revert to entry values, modified clock/simulation rates return to running/normal. Existing scripted transitions and other mods' overrides cannot be reconstructed.
* Presets: ten absolute position, rotation, speed and lens slots in `%LOCALAPPDATA%\PhotoModeExtended\Cameras.ini`. Saving replaces that slot. Use near the original location; distant scenery can take time to load.
* Photos: `%LOCALAPPDATA%\PhotoModeExtended\Photo-*.png`. No supersampling or HDR export. The game HUD may remain. Check ViceHook.log if the swap chain is unsupported.

## First gameplay check

Check the original Photo Mode, Settings and any other plugin entries before selecting the new row. Check that Back returns to gameplay, test the camera, exit, and open the pause menu again. If missing or misplaced, check `pause rows:` in ViceHook.log. ViceHook has four plugin slots. Independent menu loaders including VISE use their own layout and input hooks and may conflict. This preview has not been validated in game.

## Rebuild

Set `VH` to the extracted [ViceHook 0.28.1 Windows x64 release](https://github.com/0x000NULL/vicehook/releases/tag/v0.28.1) root. Set `VHR` to a source checkout of tag `v0.28.1`. From the plugin source in a Visual Studio x64 developer prompt:

```bat
git -C "%VHR%" apply "%CD%\vicehook-photo.patch"
cmake -S "%VHR%" -B "%VHR%\out" -DPHOTO_RUNTIME_ONLY=ON -A x64
cmake --build "%VHR%\out" --config Release --target ViceHook
build.cmd
```

ViceHook runtime and SDK by 0x000NULL; scenario IDs, weather keys and expression names referenced from the ViceHook menu lists. Native wrappers from ViceHook's adaptation of ScriptHook VI NativeDB (CC BY 4.0). See bundled notices.
