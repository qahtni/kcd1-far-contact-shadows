@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Far Contact Shadows 2.1 - installer for Windows (Steam, GOG, Epic, Xbox app).
rem Double-click it in the extracted archive, wherever that is (Downloads, Mods\FarContactShadows, ...).
rem It finds the game itself: in the folder around it (Mods\<mod>), else in every Steam library, else
rem where GOG, Epic or the Xbox app installed it. If it finds nothing it asks. To pick a folder
rem yourself, drag the game folder onto this file.
rem What it does (nothing else):
rem   1. Checks the game is closed.
rem   2. Copies the mod to Mods\FarContactShadows (unless it is already there, e.g. from Vortex).
rem   3. Adds the mod to Mods\mod_order.txt if that file exists and does not list it yet.
rem   4. Copies install\KCDFarContactShadows.asi (the plugin) and install\version.dll (Ultimate ASI
rem      Loader) next to KingdomCome.exe. The loader goes in twice, as version.dll and as dinput8.dll:
rem      on some PCs another program loads the Windows version.dll first and ours is skipped.
rem      A different version.dll or dinput8.dll that is already there is left alone.
rem   5. Updating from 1.0, 1.0.1 or 1.0.2: puts the original Engine\shadercache.pak back
rem      (those versions replaced it, this one does not).
rem   6. Copies the uninstaller to the game folder as FarContactShadows-Uninstall.bat.
rem Files are recognised by their exact size in bytes.
title Far Contact Shadows - install
set "ASI_SIZE=@ASI_SIZE@"
set "UAL_SIZE=@UAL_SIZE@"
set "STOCK=226389373"
set "TRIM=226262161"
set "SELF=%~dp0"
set "SELF=%SELF:~0,-1%"
set "ARG=%~1"
set "COPIED="
echo Far Contact Shadows 2.1 - install
call :findgame
if not defined GAME call :askgame
if not defined GAME goto :nogame
if /i "%SELF%"=="%GAME%" (set "ERR=Extract the archive into a folder of its own, for example Downloads, not into the game folder itself." & goto :fail)
echo Game folder: "%GAME%"
set "E=%GAME%\Engine"
set "MODS=%GAME%\Mods"
for %%I in ("%B%") do set "BN=Bin\%%~nxI"
tasklist /fi "imagename eq KingdomCome.exe" 2>nul | find /i "KingdomCome.exe" >nul && goto :running
if not exist "%SELF%\Data\FarContactShadows.pak" (set "ERR=Data\FarContactShadows.pak is missing from the extracted folder." & goto :fail)
if not exist "%SELF%\install\KCDFarContactShadows.asi" (set "ERR=install\KCDFarContactShadows.asi is missing from the extracted folder." & goto :fail)
if not exist "%SELF%\install\version.dll" (set "ERR=install\version.dll is missing from the extracted folder." & goto :fail)
call :size "%SELF%\install\KCDFarContactShadows.asi" SZ
if not "%SZ%"=="%ASI_SIZE%" (set "ERR=install\KCDFarContactShadows.asi is damaged. Download the mod again." & goto :fail)
call :size "%SELF%\install\version.dll" SZ
if not "%SZ%"=="%UAL_SIZE%" (set "ERR=install\version.dll is damaged. Download the mod again." & goto :fail)

rem 1. Mod files
set "MODDIR=" & set "INMODS=" & set "OTHER="
for %%I in ("%SELF%\..") do if /i "%%~fI"=="%MODS%" set "MODDIR=%SELF%"
if defined MODDIR set "INMODS=1"
for /d %%D in ("%MODS%\*") do if exist "%%~fD\Data\FarContactShadows.pak" call :modcopy "%%~fD"
if not defined OTHER goto :onecopy
set "ERR=There is another copy of this mod in Mods\%OTHER%. Delete that folder (or remove it in Vortex), then run this again."
goto :fail
:onecopy
if defined INMODS goto :modready
if defined MODDIR findstr /m /i /l /c:"FarContactShadows.pak" "%MODS%\vortex.deployment*.json" >nul 2>&1 && goto :modready
if not defined MODDIR set "MODDIR=%MODS%\FarContactShadows"
if not exist "%MODDIR%\Data" mkdir "%MODDIR%\Data" 2>nul
copy /y "%SELF%\mod.manifest" "%MODDIR%\mod.manifest" >nul || goto :copyfail
copy /y "%SELF%\Data\FarContactShadows.pak" "%MODDIR%\Data\FarContactShadows.pak" >nul || goto :copyfail
copy /y "%SELF%\README.txt" "%MODDIR%\README.txt" >nul
set "COPIED=1"
:modready
for %%I in ("%MODDIR%") do set "NAME=%%~nxI"
if defined COPIED (echo Mod files: copied to "Mods\%NAME%".) else echo Mod files: "Mods\%NAME%" already in place.

rem 2. mod_order.txt (when it exists, the game loads only the mods listed in it)
set "MO=%MODS%\mod_order.txt"
if not exist "%MO%" (echo mod_order.txt: not present, nothing to add.& goto :plugin)
set "LISTED="
for /f "usebackq eol=| delims=" %%L in ("%MO%") do if /i "%%L"=="%NAME%" set "LISTED=1"
if defined LISTED (echo mod_order.txt: already lists the mod.& goto :plugin)
> "%MO%.fcs-tmp" (for /f "usebackq eol=| delims=" %%L in ("%MO%") do echo(%%L)
>> "%MO%.fcs-tmp" echo(%NAME%
move /y "%MO%.fcs-tmp" "%MO%" >nul || (set "ERR=Could not add the mod to Mods\mod_order.txt." & goto :fail)
echo mod_order.txt: added "%NAME%".

rem 3. The plugin and its loader
:plugin
copy /y /b "%SELF%\install\KCDFarContactShadows.asi" "%B%\KCDFarContactShadows.asi" >nul || goto :copyfail
del /q "%B%\KCDFarContactShadows.log" 2>nul
echo Plugin: %BN%\KCDFarContactShadows.asi copied.
call :loader dinput8.dll
call :loader version.dll
if defined LOADERR goto :copyfail
copy /y "%SELF%\install\Ultimate-ASI-Loader-LICENSE.txt" "%B%\Ultimate-ASI-Loader-LICENSE.txt" >nul 2>nul

rem 4. Update from 1.0 - 1.0.2: the original shader cache goes back
set "CUR=" & set "ORIG="
if exist "%E%\shadercache.pak" call :size "%E%\shadercache.pak" CUR
if exist "%E%\shadercache.pak.original" call :size "%E%\shadercache.pak.original" ORIG
if not "%ORIG%"=="%STOCK%" goto :noold
if "%CUR%"=="%STOCK%" goto :noold
if defined CUR if not "%CUR%"=="%TRIM%" goto :noold
move /y "%E%\shadercache.pak.original" "%E%\shadercache.pak" >nul || (set "ERR=Could not put Engine\shadercache.pak.original back as shadercache.pak. Try right-click, Run as administrator." & goto :fail)
echo Shader cache: the original Engine\shadercache.pak is back (older versions of this mod replaced it).
goto :uninstaller
:noold
if "%CUR%"=="%TRIM%" echo Shader cache: still the one from an older version of this mod, and its backup is gone. The mod works with it. Before you remove the mod, get the original back: Steam, Verify integrity of game files.

:uninstaller
copy /y "%SELF%\Uninstall-Windows.bat" "%GAME%\FarContactShadows-Uninstall.bat" >nul && echo Uninstaller copied to the game folder: FarContactShadows-Uninstall.bat
echo.
echo Done. Start the game; the first start builds the new shadow shader once.
echo To check: %BN%\KCDFarContactShadows.log then says "stock shader refused".
echo.
pause
exit /b 0

:loader
set "CUR="
if exist "%B%\%~1" call :size "%B%\%~1" CUR
if defined CUR if not "%CUR%"=="%UAL_SIZE%" (echo Loader: %BN%\%~1 is already there and is a different file. Left alone.& exit /b)
copy /y /b "%SELF%\install\version.dll" "%B%\%~1" >nul || (set "LOADERR=1" & exit /b)
echo Loader: %BN%\%~1 copied (Ultimate ASI Loader).
exit /b

:copyfail
set "ERR=Could not copy into the game folder (no permission?). Try right-click, Run as administrator. Xbox app: the game folder must be open for changes (right-click the game, Manage, Files)."
goto :fail
:modcopy
if not defined MODDIR (set "MODDIR=%~1" & exit /b)
if /i not "%~1"=="%MODDIR%" set "OTHER=%~nx1"
exit /b
:nogame
set "ERR=No Kingdom Come: Deliverance in that folder. It is the folder that holds Bin, Data and Engine."
goto :fail
:running
set "ERR=The game is running. Close it first."
:fail
echo.
setlocal EnableDelayedExpansion
echo ERROR: !ERR!
endlocal
echo Nothing more was changed.
echo.
pause
exit /b 1

:size
set "%~2=%~z1"
exit /b

@FINDGAME@
