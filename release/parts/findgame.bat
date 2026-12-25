rem Game folder search. Sets GAME (holds Engine and Mods) and B (the folder in Bin that holds
rem KingdomCome.exe; its name differs: Win64 on Steam, GOG and Xbox, Win64MasterMasterEpicPGO on Epic).
:findgame
set "GAME=" & set "B="
call :trydir "%SELF%\..\.."
call :trydir "%SELF%"
if defined ARG call :tryany "%ARG%"
if defined GAME exit /b
rem Steam: every library
set "STEAM="
for /f "tokens=2,*" %%A in ('reg query "HKCU\Software\Valve\Steam" /v SteamPath 2^>nul ^| find /i "SteamPath"') do set "STEAM=%%B"
if not defined STEAM set "STEAM=%ProgramFiles(x86)%\Steam"
set "STEAM=%STEAM:/=\%"
call :trydir "%STEAM%\steamapps\common\KingdomComeDeliverance"
rem Steam and Epic write their files in UTF-8: without the code page a folder with letters like u-umlaut is not found.
set "CP="
for /f "tokens=2 delims=:." %%C in ('chcp') do set "CP=%%C"
chcp 65001 >nul 2>nul
if exist "%STEAM%\steamapps\libraryfolders.vdf" for /f usebackq^ tokens^=2^,4^ delims^=^" %%A in ("%STEAM%\steamapps\libraryfolders.vdf") do if /i "%%A"=="path" call :tryesc "%%B" "\steamapps\common\KingdomComeDeliverance"
if defined CP chcp %CP% >nul 2>nul
if defined GAME exit /b
rem GOG: the folder of every installed game is in the registry
for %%K in ("HKLM\SOFTWARE\WOW6432Node\GOG.com\Games" "HKLM\SOFTWARE\GOG.com\Games") do for /f "tokens=2,*" %%A in ('reg query %%K /s /v path 2^>nul ^| find "REG_SZ"') do call :trydir "%%B"
if defined GAME exit /b
rem Epic: one text file per installed game
if defined CP chcp 65001 >nul 2>nul
for %%F in ("%ProgramData%\Epic\EpicGamesLauncher\Data\Manifests\*.item") do for /f "tokens=2,3 delims=:" %%A in ('findstr /i "InstallLocation" "%%~fF" 2^>nul') do (set "L=%%A:%%B" & call :tryepic)
if defined CP chcp %CP% >nul 2>nul
if defined GAME exit /b
rem Xbox app: X:\XboxGames\<game>\Content
for %%D in (C D E F G H I J K L M N) do for %%X in ("XboxGames" "Xbox Games") do if exist "%%D:\%%~X\" for /d %%G in ("%%D:\%%~X\King*") do call :trydir "%%~fG\Content"
call :trydir "%ProgramFiles(x86)%\GOG Galaxy\Games\Kingdom Come Deliverance"
call :trydir "%ProgramFiles%\Epic Games\KingdomComeDeliverance"
exit /b
rem a path from Epic's file:  "C:\\Games\\KingdomComeDeliverance",
:tryepic
set "L=%L:"=%"
set "L=%L:,=%"
for /f "tokens=*" %%P in ("%L%") do call :tryesc "%%P" ""
exit /b
:tryesc
set "L=%~1"
set "L=%L:\\=\%"
call :trydir "%L%%~2"
exit /b
rem the game folder, or anything inside it down to KingdomCome.exe, or the Xbox folder around Content
:tryany
set "L=%~1"
call :trydir "%L%"
call :trydir "%L%\Content"
call :trydir "%L%\.."
call :trydir "%L%\..\.."
call :trydir "%L%\..\..\.."
exit /b
:trydir
if defined GAME exit /b
if not exist "%~1\Engine\" exit /b
rem More than one: the known names win, Epic's first (some players have a copy of it named Win64, but Epic starts its
rem own), then Win64; the others are backups such as "Win64 - Copy".
if exist "%~1\Bin\Win64MasterMasterEpicPGO\KingdomCome.exe" set "B=%~f1\Bin\Win64MasterMasterEpicPGO"
if not defined B if exist "%~1\Bin\Win64\KingdomCome.exe" set "B=%~f1\Bin\Win64"
if not defined B for /d %%V in ("%~1\Bin\*") do if exist "%%~fV\KingdomCome.exe" set "B=%%~fV"
if defined B set "GAME=%~f1"
exit /b

rem Nothing found: ask for it.
:askgame
echo.
echo Kingdom Come: Deliverance was not found by itself. Where is it installed?
echo   GOG Galaxy: click the game, then the settings icon next to Play ^> Manage installation ^> Show folder.
echo   Epic: Library ^> the three dots next to the game ^> Manage ^> the folder icon.
echo   Xbox app: right-click the game ^> Manage ^> Files ^> Browse.
echo Copy the folder's path from the address bar, paste it here and press Enter
echo (or close this window, and drag the game folder onto this file).
set "ARG="
set /p "ARG=Folder: "
if not defined ARG exit /b
set "ARG=%ARG:"=%"
if defined ARG call :tryany "%ARG%"
exit /b
