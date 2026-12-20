@echo off
rem Builds CutsceneFGAutoToggle.asi with Visual Studio (x64 Native Tools Command Prompt for VS 2022 or newer).
if not exist build mkdir build
cl /nologo /O2 /W4 /LD /MT src\CutsceneFGAutoToggle.c /Fo:build\ /Fe:build\CutsceneFGAutoToggle.asi /link user32.lib kernel32.lib
