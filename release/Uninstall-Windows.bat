@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Far Contact Shadows 2.1.2 - uninstaller for Windows (Steam, GOG, Epic, Xbox app).
rem Works from the game folder (the installer leaves a copy there as FarContactShadows-Uninstall.bat),
rem from Mods\FarContactShadows, or from the extracted archive anywhere else (it then finds the game
rem the same way the installer does; or drag the game folder onto this file).
rem What it does:
rem   1. Deletes KCDFarContactShadows.asi and its log next to KingdomCome.exe.
rem   2. Deletes version.dll and dinput8.dll there if they are the loader this mod installs and no
rem      other .asi plugin is left (another plugin would still need them).
rem   3. If a 1.0 - 1.0.2 shader cache is still in place: puts the original Engine\shadercache.pak back.
rem   4. Deletes the mod folder and its line in Mods\mod_order.txt
rem      (skipped for a Vortex-installed copy: remove that one in Vortex).
rem   5. Deletes FarContactShadows-Uninstall.bat from the game folder.
rem Files are recognised by their exact size in bytes.
title Far Contact Shadows - uninstall
set "UAL_SIZE=@UAL_SIZE@"
set "STOCK=226389373"
set "TRIM=226262161"
set "SELF=%~dp0"
set "SELF=%SELF:~0,-1%"
set "ARG=%~1"
set "SELFDEL="
set "LEFT="
echo Far Contact Shadows 2.1.2 - uninstall
rem The copy in the game folder is for that folder only: without KingdomCome.exe there it must not go on to another copy of the game.
if not defined ARG if /i "%~n0"=="FarContactShadows-Uninstall" set "ARG=%SELF%"
call :findgame
if not defined GAME if not defined ARG call :askgame
if not defined GAME goto :nogame
echo Game folder: "%GAME%"
set "E=%GAME%\Engine"
set "MODS=%GAME%\Mods"
for %%I in ("%B%") do set "BN=Bin\%%~nxI"
tasklist /fi "imagename eq KingdomCome.exe" 2>nul | find /i "KingdomCome.exe" >nul && goto :running

rem 1. Shader cache of 1.0 - 1.0.2 (first: without the mod, that cache means no sun shadows)
set "CUR=" & set "ORIG="
if exist "%E%\shadercache.pak" for %%I in ("%E%\shadercache.pak") do set "CUR=%%~zI"
if exist "%E%\shadercache.pak.original" for %%I in ("%E%\shadercache.pak.original") do set "ORIG=%%~zI"
if "%CUR%"=="%TRIM%" goto :oldcache
if defined CUR goto :sparebackup
:oldcache
if not "%ORIG%"=="%STOCK%" goto :nobackup
move /y "%E%\shadercache.pak.original" "%E%\shadercache.pak" >nul || (set "ERR=Could not restore Engine\shadercache.pak. Try right-click, Run as administrator." & goto :fail)
echo Shader cache: original restored.
goto :plugin
:sparebackup
if "%CUR%"=="%STOCK%" if "%ORIG%"=="%STOCK%" del /q "%E%\shadercache.pak.original" && echo Shader cache: already the original. Removed the spare backup Engine\shadercache.pak.original.

rem 2. The plugin and its loader
:plugin
del /q "%B%\KCDFarContactShadows.asi" "%B%\KCDFarContactShadows.log" "%B%\KCDFarContactShadows.ini" 2>nul
if exist "%B%\KCDFarContactShadows.asi" (set "ERR=Could not delete %BN%\KCDFarContactShadows.asi. Try right-click, Run as administrator." & goto :fail)
echo Plugin: "%BN%\KCDFarContactShadows.asi" removed.
set "OTHER="
if exist "%B%\*.asi" set "OTHER=1"
rem the loader also looks in these folders and in every folder inside them
for %%D in (scripts plugins update) do dir /s /b /a-d "%B%\%%D\*.asi" >nul 2>nul && set "OTHER=1"
if defined OTHER (echo Loader: another .asi plugin is still in "%BN%". The loader is left in place for it.& goto :mods)
call :unload dinput8.dll
call :unload version.dll
if not exist "%B%\version.dll" if not exist "%B%\dinput8.dll" del /q "%B%\Ultimate-ASI-Loader-LICENSE.txt" 2>nul

rem 3. The mod folder
:mods
set "VORTEX="
rem "<" because findstr cannot open a file in a folder with letters like u-umlaut, and no pipe: it reads percent signs a second time
for %%V in ("%MODS%\vortex.deployment*.json") do findstr /i /l /c:"FarContactShadows.pak" < "%%~fV" >nul && set "VORTEX=1"
for /d %%D in ("%MODS%\*") do if exist "%%~fD\Data\FarContactShadows.pak" (set "D=%%~fD" & set "N=%%~nxD" & call :removemod)
if defined LEFT (set "ERR=Not everything could be deleted, see above. Close programs that use the game folder, or try right-click, Run as administrator." & goto :fail)
if /i not "%SELF%"=="%GAME%" del /q "%GAME%\FarContactShadows-Uninstall.bat" 2>nul
echo.
echo Done. The game is back to its original shadows.
echo.
pause
if defined SELFDEL goto :delmodfolder
if /i "%SELF%"=="%GAME%" goto :delself
exit /b 0

:unload
if not exist "%B%\%~1" exit /b
for %%I in ("%B%\%~1") do set "CUR=%%~zI"
if not "%CUR%"=="%UAL_SIZE%" (echo Loader: "%BN%\%~1" is not the file this mod installs. Left alone.& exit /b)
del /q "%B%\%~1" 2>nul
if exist "%B%\%~1" (set "LEFT=1" & echo Loader: could not delete "%BN%\%~1".& exit /b)
echo Loader: "%BN%\%~1" removed.
exit /b

:removemod
if defined VORTEX (echo "Mods\%N%" was installed by Vortex: remove the mod in Vortex now.& exit /b)
rem only the files of this mod: there may be other mods or files of the player in the same folder
del /q "%D%\Data\FarContactShadows.pak" 2>nul
if exist "%D%\Data\FarContactShadows.pak" (set "LEFT=1" & echo Could not delete "Mods\%N%".& exit /b)
if exist "%D%\mod.manifest" (find /i "Far Contact Shadows" < "%D%\mod.manifest" >nul || goto :notours)
del /q "%D%\mod.manifest" "%D%\README.txt" 2>nul
del /q "%D%\Install-Windows.bat" "%D%\Install-Linux-SteamDeck.sh" "%D%\Uninstall-Linux-SteamDeck.sh" 2>nul
del /q "%D%\install\version.dll" "%D%\install\Ultimate-ASI-Loader-LICENSE.txt" 2>nul
if /i not "%D%"=="%SELF%" del /q "%D%\Uninstall-Windows.bat" 2>nul
:notours
rem shadercache_fcs.pak: from 1.0.1 and 1.0.2
for %%F in (KCDFarContactShadows.asi Bend-Studio-SSS-LICENSE.txt shadercache_fcs.pak) do del /q "%D%\install\%%F" 2>nul
rmdir "%D%\Data" 2>nul
rmdir "%D%\install" 2>nul
if /i not "%D%"=="%SELF%" rmdir "%D%" 2>nul
if not exist "%D%\" goto :modgone
if /i not "%D%"=="%SELF%" goto :modstays
set "STAYS="
for /d %%F in ("%D%\*") do set "STAYS=1"
for %%F in ("%D%\*") do if /i not "%%~nxF"=="Uninstall-Windows.bat" set "STAYS=1"
if defined STAYS goto :modstays
set "SELFDEL=1"
echo "Mods\%N%" gets deleted after you press a key.
goto :order
:modstays
if /i "%D%"=="%SELF%" set "SELFDEL=1"
echo This mod's files in "Mods\%N%" are deleted. The folder stays: there are other files in it.
exit /b
:modgone
echo Deleted "Mods\%N%".
:order
if not exist "%MODS%\mod_order.txt" exit /b
type "%MODS%\mod_order.txt" >nul 2>nul || (echo mod_order.txt: could not be read. Remove the line "%N%" yourself.& exit /b)
> "%MODS%\mod_order.txt.fcs-tmp" (for /f "usebackq eol=| delims=" %%L in ("%MODS%\mod_order.txt") do if /i not "%%L"=="%N%" echo.%%L)
move /y "%MODS%\mod_order.txt.fcs-tmp" "%MODS%\mod_order.txt" >nul && echo mod_order.txt: removed "%N%".
exit /b

:delmodfolder
(goto) 2>nul & cd /d "%GAME%" & del /q "%~f0" & rmdir "%SELF%" 2>nul
:delself
(goto) 2>nul & del /q "%~f0"

:nobackup
set "ERR=Engine\shadercache.pak is missing or is the one from an older version of this mod, and the backup shadercache.pak.original is not there. Get the original back first: Steam, right-click the game, Properties, Installed Files, Verify integrity of game files (GOG Galaxy: Manage installation, Verify / Repair). Then run this again."
goto :fail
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
echo.
pause
exit /b 1


@FINDGAME@
