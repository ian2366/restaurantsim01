@echo off
setlocal EnableExtensions EnableDelayedExpansion
title restaurantsim01 - SteamVR

rem ============================================================
rem  Start the game with SteamVR as the OpenXR runtime (#19).
rem  Different headsets / PCs may default to another OpenXR runtime
rem  (e.g. HTC VIVE Streaming), which can make the controllers dead.
rem  XR_RUNTIME_JSON only affects this game; system settings are not changed.
rem  If SteamVR is not found, the game starts normally.
rem  Keep this file ASCII only: cmd misreads UTF-8 text in .bat files.
rem ============================================================

set "GAME_EXE=%~dp0restaurantsim01.exe"
if not exist "%GAME_EXE%" goto :no_game

set "STEAMVR_JSON="

rem 1) SteamVR install path recorded by SteamVR itself (LOCALAPPDATA\openvr\openvrpaths.vrpath)
for /f "usebackq delims=" %%P in (`powershell -NoProfile -ExecutionPolicy Bypass -Command "try { $j = Get-Content -Raw -ErrorAction Stop -LiteralPath (Join-Path $env:LOCALAPPDATA 'openvr\openvrpaths.vrpath') | ConvertFrom-Json; foreach ($r in $j.runtime) { $f = Join-Path $r 'steamxr_win64.json'; if (Test-Path -LiteralPath $f) { $f; break } } } catch {}"`) do (
    if not defined STEAMVR_JSON set "STEAMVR_JSON=%%P"
)
if defined STEAMVR_JSON goto :found

rem 2) Steam install path from the registry
for /f "tokens=2,*" %%A in ('reg query "HKCU\Software\Valve\Steam" /v SteamPath 2^>nul ^| "%SystemRoot%\System32\find.exe" "SteamPath"') do (
    if exist "%%B\steamapps\common\SteamVR\steamxr_win64.json" set "STEAMVR_JSON=%%B\steamapps\common\SteamVR\steamxr_win64.json"
)
if defined STEAMVR_JSON goto :found

rem 3) Default install path
set "DEFAULT_JSON=%ProgramFiles(x86)%\Steam\steamapps\common\SteamVR\steamxr_win64.json"
if exist "!DEFAULT_JSON!" set "STEAMVR_JSON=!DEFAULT_JSON!"
if defined STEAMVR_JSON goto :found

echo [WARNING] SteamVR not found. Starting with this PC's default OpenXR runtime.
echo           If the controllers do not respond, install Steam and SteamVR first.
timeout /t 5 >nul
goto :run

:found
echo Using SteamVR as the OpenXR runtime:
echo   !STEAMVR_JSON!
set "XR_RUNTIME_JSON=!STEAMVR_JSON!"

:run
echo Starting the game...
start "" "%GAME_EXE%" %*
exit /b 0

:no_game
echo [ERROR] restaurantsim01.exe not found. Put this file in the game folder, next to restaurantsim01.exe.
pause
exit /b 1
