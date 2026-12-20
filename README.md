# Cutscene FG Auto Toggle (Silent Hill: Townfall)

Turns OptiScaler frame generation **off during cutscenes** and **back on afterwards**.

With frame gen on, Townfall's cutscenes show a frame-skip effect at camera cuts: at each hard cut the engine resets its temporal history, so interpolated frames are dropped or wrong and frame pacing breaks. With frame gen off during cutscenes, they stay smooth.

Download: 
- Nexusmods : https://www.nexusmods.com/silenthilltownfall/mods/166
- Github : https://github.com/Caedren/-sh-townfall-CutsceneFGAutoToggle

## How it works

Two small parts, no external process and no PowerShell:

1. **UE4SS Lua mod** (`ue4ss/Mods/CutsceneFGToggle/Scripts/main.lua`): detects cutscenes (Level Sequences from `/Game/Townfall/Animation/Cinematics/` that are playing) and writes `cut` or `game` to `state.txt` in its folder.
2. **OptiScaler ASI plugin** (`CutsceneFGAutoToggle.asi`): loaded by OptiScaler itself (not a proxy dll, so it does not conflict with `winmm.dll`, `dxgi.dll` or other loaders). It reads `state.txt` and, when the state changes, posts OptiScaler's FG toggle key to the game window (`WM_KEYDOWN` / `WM_KEYUP` through `PostMessage`). OptiScaler reads that key through its window hook.

The FG toggle key is read automatically from `OptiScaler.ini` (`[Menu] FGShortcutKey`, End when not set), again before every key press. It can be forced in `CutsceneFGAutoToggle.ini`.

With an OptiScaler build that has the plugin API, a **Cutscene FG** tab appears under PLUGINS in the OptiScaler menu (status, key, method, resync button).

## Install

Copy into `SILENT HILL Townfall\Townfall\Binaries\Win64\`:

- `ue4ss\Mods\CutsceneFGToggle\` (needs UE4SS)
- `CutsceneFGAutoToggle.asi` and `CutsceneFGAutoToggle.ini` into OptiScaler's plugins folder:
  - `OptiScaler\plugins\` if there is an `OptiScaler` folder next to the game exe (RHI install),
  - otherwise `plugins\` next to the game exe.

Then in `OptiScaler.ini`, section `[Plugins]`: `LoadAsiPlugins=true`.

The OptiScaler log shows which folder it checks (`Checking ... for *.asi`) and `Loaded: ...CutsceneFGAutoToggle.asi`.

## Settings (`CutsceneFGAutoToggle.ini`, all optional)

| Key | Default | Meaning |
|---|---|---|
| `FGKey` | auto (from OptiScaler.ini) | Virtual-key code, e.g. `0x79` for F10 |
| `Method` | 0 | 0 = message to the game window, 1 = global key press (only when the game has the focus) |
| `StateFile` | auto | Path of `state.txt` written by the Lua mod |
| `PollMs` | 100 | How often `state.txt` is checked (50 to 1000 ms) |

## Build

- **Visual Studio** (x64 Native Tools Command Prompt): `build_msvc.bat`
- **Zig** (any OS): `./build_zig.sh` (`pip install ziglang` then `ZIG="python -m ziglang" ./build_zig.sh` also works)
- **GitHub Actions**: every push builds the plugin with MSVC and uploads it as an artifact.

Output: `build/CutsceneFGAutoToggle.asi`.

## Files

- `src/CutsceneFGAutoToggle.c`: the plugin, plain C, Windows API only (`user32`, `kernel32`).
- `src/optiscaler_plugin.h`: OptiScaler plugin API header, MIT licensed (see `src/optiscaler_plugin.LICENSE`).
- `mod/`: the files to install, laid out like the game's `Win64` folder.

## Credits

- OptiScaler team for OptiScaler and its plugin API
- UE4SS team
- Simon3Sarkis for the Townfall traversal stutter fix
- Written with the help of an AI assistant (Claude), tested in game by the author.

License: MIT
