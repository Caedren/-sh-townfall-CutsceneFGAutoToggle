Cutscene FG Auto Toggle for Silent Hill: Townfall - v1.1
=========================================================

WHAT IT DOES
------------
Turns OptiScaler frame generation OFF when a cutscene starts and back ON when it ends.
With frame gen on, cutscenes show a frame-skip effect at camera cuts. With frame gen
off during cutscenes, they stay smooth.

REQUIREMENTS
------------
- UE4SS for Silent Hill: Townfall: https://www.nexusmods.com/silenthilltownfall/mods/4
  (if you use Ultra+, UE4SS is already installed)
- OptiScaler with frame generation active and ASI plugin loading enabled (see below)

INSTALL
-------
1. Copy the ue4ss folder into:
   SILENT HILL Townfall\Townfall\Binaries\Win64\
2. Copy CutsceneFGAutoToggle.asi and CutsceneFGAutoToggle.ini into OptiScaler's plugins folder:
   - Win64\OptiScaler\plugins\   if you have an OptiScaler folder next to the game exe (RHI install)
   - Win64\plugins\              otherwise
   (create the plugins folder if it does not exist)
3. Open OptiScaler.ini (next to the game exe), find the [Plugins] section and set:
   LoadAsiPlugins=true
4. Start the game with frame generation ON.

The plugin is NOT a winmm.dll / dxgi.dll proxy: OptiScaler loads it itself,
so it works alongside the traversal stutter fix and other loaders.

FG TOGGLE KEY
-------------
Detected automatically from OptiScaler.ini (FGShortcutKey), End if not set.
If you change the key in OptiScaler's menu, click Save INI: the plugin picks it up.
To force a key, edit CutsceneFGAutoToggle.ini: FGKey=0x79 (F10 for example).

GOOD TO KNOW
------------
- Don't press the FG toggle key yourself: it inverts the logic. Press it once more,
  or use the Resync button in the OptiScaler menu (PLUGINS > Cutscene FG).
- Nothing happens? Check the OptiScaler log for "Loaded: ...CutsceneFGAutoToggle.asi".
  If it loads but FG does not toggle, set Method=1 in CutsceneFGAutoToggle.ini.
- Log: [CutsceneFG] lines in ue4ss\UE4SS.log, and plugin lines in the OptiScaler log.
- Source code: [GITHUB LINK]

UNINSTALL
---------
Delete ue4ss\Mods\CutsceneFGToggle and the two CutsceneFGAutoToggle files from the plugins folder.
If you installed v1.0, you can delete watcher.ps1, Start_watcher.bat and state.txt from
ue4ss\Mods\CutsceneFGToggle: they are no longer used.

Tested on one PC only (RTX 4080 SUPER, Ryzen 7 5800X3D, Windows 11, game v1.6).
Written with the help of an AI assistant (Claude).
