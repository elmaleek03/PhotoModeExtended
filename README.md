# Photo Mode Extended

A native mod that extends the game's **own** Photo Mode: free camera, no camera collision, wider zoom and roll, light presets, and photos at 2X or 4X the screen's resolution. It does not add a separate camera or pause menu.

It is C++ compiled to a native library that a mod loader puts into the running game:

| System | Output | Loaded by |
| --- | --- | --- |
| Windows x64 | `PhotoModeExtended.asi` (a DLL) | [VISE](https://github.com/letilav0/VISE), plugin ABI 1.6 or later |
| Linux x64 | `libphoto_mode_extended.so` | PengVIn's own mod loader, interface 1.6 or later |

Current version: **0.9.3**. Works only with **game build 1.0.2.1**, in offline story mode. On any other build it changes nothing. The game and the launchers are not included.

## Launchers

| Launcher | How it works there |
| --- | --- |
| VODKA | Install VISE, then put the `.asi` in `plugins`. VISE plugins are separate from VODKA's native `mods` folder. |
| Coroq | Does not load `.asi` files itself. It would need a loader that Coroq accepts as a script hook and that can host VISE plugins. Not tested. |
| Other Windows runners | Should work where VISE 1.6+ ABI works. See VISE's own list of runners. |
| PengVIn (Linux) | Uses the separate `.so` build. VISE is not needed. See [linux/README.md](linux/README.md). |

## Install on Windows

1. Close the game and install VISE in the folder that holds the runner's `.exe`.
2. Copy `PhotoModeExtended.asi` into the `plugins` folder there. Replace any older version; do not keep two.
3. Start the game and open **Photo Mode** from the pause menu.
4. If nothing changed, look for `PhotoModeExtended` in `vise.log`. `native Photo Mode hooks installed` means it loaded.

To uninstall, delete the file and restart the game.

## Controls

A controller is needed. Xbox names are in brackets.

| Buttons | What they do |
| --- | --- |
| Options or Share (Menu or View) | Switch between orbit camera and free camera |
| Left stick / right stick | Fly / look, in free camera |
| R2 / L2 (RT / LT) | Rise / sink, in free camera |
| Options + D-pad up / down | Zoom in / out (field of view) |
| Options + D-pad left / right | Roll |
| Options + R1 | Open the extra tab: light presets, look and fly speed, high-res photo |

High-res photos are saved as PNG in `Pictures\PhotoModeExtended`. The full manual, including light presets, high-res photo tips and log messages, is in [NATIVE.md](NATIVE.md).

## Status

* **Confirmed in game:** no collision, free camera, rise and sink, high-res photos.
* **Tested offline only:** keeping zoom, roll and loaded lights in step with the stock menu (new in 0.9.3), and the PengVIn build.
* **Not possible for now:** running time or shutter blur inside Photo Mode. Versions 0.8.0 to 0.8.2 tried it, and it hung or crashed the game.

## Build

The tests run code from the real game executable without starting the game, so you need your own copy of build 1.0.2.1.

**Windows** needs the Visual Studio C++ tools (x64) and a VISE source checkout:

```bat
set VISE=C:\path\to\VISE
set GAME=C:\path\to\game_scarlett_master.exe
build-native.cmd
```

This builds the plugin, runs the tests and makes `PhotoModeExtended-Native-0.9.3.zip`. The plugin itself is in `native-package\plugins`.

**Linux** needs g++ 13 and zlib1g-dev:

```sh
GAME=/path/game_scarlett_master.exe VISE=/path/to/VISE linux/build.sh
```

This makes `PhotoModeExtended-PengVIn-0.9.3.tar.gz`.

For a new version, change the number in `native_photo.cpp`, `build-native.cmd`, `linux/build.sh`, `linux/mod.toml`, `NATIVE.md`, `linux/README.md` and this file.

## Source

| Files | What they are |
| --- | --- |
| `native_photo.cpp` | The mod, shared by Windows and Linux |
| `hires.h`, `window_shot.h` | Joining high-res photo parts; capturing the game window on Windows |
| `linux/` | PengVIn host, platform code, build script and readme |
| `native-test.cpp`, `hires-test.cpp`, `test-scene.h` | Offline tests |
| `native-recorder.cpp`, `native-recorder-test.cpp`, `build-recorder.cmd` | Developer tool that logs the game's script calls in Photo Mode. Not part of the mod |

Two older editions are kept for reference. They used their own camera and panel, and share `photo.cpp`, `camera.h` and `controller.h`:

| Edition | Output | Build | Manual |
| --- | --- | --- | --- |
| ViceHook preview | `ZPhotoModeExtended.dll` and a modified `ViceHook.dll`, for the `mods` folder | `build.cmd` | [VICEHOOK.md](VICEHOOK.md) |
| VISE preview 0.4.1 | `PhotoModeExtended.asi` | `build-vise.cmd` | [VISE.md](VISE.md) |

Do not install an older edition together with the current one.

## Credits

* [VISE](https://github.com/letilav0/VISE) by letilav0 (MIT): plugin interface.
* PengVIn mod interface: [linux/PENGVIN-MOD-LICENSE](linux/PENGVIN-MOD-LICENSE). zlib, in the Linux build: [linux/ZLIB-LICENSE](linux/ZLIB-LICENSE).
* [ViceHook](https://github.com/0x000NULL/vicehook) by 0x000NULL (MIT) and the ScriptHook VI NativeDB (CC BY 4.0): older editions only.

This project has no licence of its own yet. It is unofficial and not affiliated with Rockstar Games or Take-Two.
