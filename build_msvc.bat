@echo off
rem Builds CutsceneFGAutoToggle.asi with Visual Studio (2022 or newer, "Desktop development with C++").
rem Works from any command prompt: finds Visual Studio itself if cl.exe is not already available.
setlocal

where cl >nul 2>nul
if errorlevel 1 (
    for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
    )
)

where cl >nul 2>nul
if errorlevel 1 (
    echo Visual Studio C++ tools not found.
    exit /b 1
)

if not exist build mkdir build
cl /nologo /O2 /W4 /LD /MT src\CutsceneFGAutoToggle.c /Fo:build\ /Fe:build\CutsceneFGAutoToggle.asi /link user32.lib kernel32.lib
exit /b %errorlevel%
