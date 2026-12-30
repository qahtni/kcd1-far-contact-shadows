rem Game folder search. Sets GAME (holds Engine and Mods) and B (the folder in Bin that holds
rem KingdomCome.exe; its name differs: Win64 on Steam, GOG and Xbox, Win64MasterMasterEpicPGO on Epic).
rem Paths are handed over in P: "call" would read the percent signs of an argument a second time.
:findgame
set "GAME=" & set "B="
rem a folder given as the argument: that one or none, never another copy
if defined ARG (set "P=%ARG%" & call :tryany & exit /b)
set "P=%SELF%\..\.." & call :trydir
set "P=%SELF%" & call :trydir
set "P=%SELF%\.." & call :trydir
if defined GAME exit /b
rem Steam: every library
set "STEAM="
for /f "tokens=2,*" %%A in ('reg query "HKCU\Software\Valve\Steam" /v SteamPath 2^>nul ^| find /i "SteamPath"') do set "STEAM=%%B"
rem With "Run as administrator" and another account the line above finds nothing: this one is the same for everybody.
if not defined STEAM for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\WOW6432Node\Valve\Steam" /v InstallPath 2^>nul ^| find /i "InstallPath"') do set "STEAM=%%B"
if not defined STEAM set "STEAM=%ProgramFiles(x86)%\Steam"
set "STEAM=%STEAM:/=\%"
set "P=%STEAM%\steamapps\common\KingdomComeDeliverance" & call :trydir
rem Steam and Epic write their files in UTF-8: without the code page a folder with letters like u-umlaut is not found.
set "CP="
for /f "tokens=2 delims=:." %%C in ('chcp') do set "CP=%%C"
chcp 65001 >nul 2>nul
if exist "%STEAM%\steamapps\libraryfolders.vdf" for /f usebackq^ tokens^=2^,4^ delims^=^" %%A in ("%STEAM%\steamapps\libraryfolders.vdf") do if /i "%%A"=="path" (set "L=%%B" & set "X=\steamapps\common\KingdomComeDeliverance" & call :tryesc)
if defined CP chcp %CP% >nul 2>nul
if defined GAME exit /b
rem GOG: the folder of every installed game is in the registry
for %%K in ("HKLM\SOFTWARE\WOW6432Node\GOG.com\Games" "HKLM\SOFTWARE\GOG.com\Games") do for /f "tokens=2,*" %%A in ('reg query %%K /s /v path 2^>nul ^| find "REG_SZ"') do (set "P=%%B" & call :trydir)
if defined GAME exit /b
rem Epic: one text file per installed game
if defined CP chcp 65001 >nul 2>nul
for %%F in ("%ProgramData%\Epic\EpicGamesLauncher\Data\Manifests\*.item") do for /f "tokens=2,3 delims=:" %%A in ('findstr /i "InstallLocation" "%%~fF" 2^>nul') do (set "L=%%A:%%B" & call :tryepic)
if defined CP chcp %CP% >nul 2>nul
if defined GAME exit /b
rem Xbox app: X:\XboxGames\<game>\Content
for %%D in (C D E F G H I J K L M N) do for %%X in ("XboxGames" "Xbox Games") do if exist "%%D:\%%~X\" for /d %%G in ("%%D:\%%~X\King*") do (set "P=%%~fG\Content" & call :trydir)
set "P=%ProgramFiles(x86)%\GOG Galaxy\Games\Kingdom Come Deliverance" & call :trydir
set "P=%ProgramFiles%\Epic Games\KingdomComeDeliverance" & call :trydir
exit /b
rem a path from Epic's file:  "C:\\Games\\KingdomComeDeliverance",
:tryepic
set "L=%L:"=%"
if "%L:~-1%"=="," set "L=%L:~0,-1%"
for /f "tokens=*" %%P in ("%L%") do (set "L=%%~P" & set "X=" & call :tryesc)
exit /b
:tryesc
set "L=%L:\\=\%"
set "P=%L%%X%" & call :trydir
exit /b
rem the game folder, or anything inside it down to KingdomCome.exe, or the Xbox folder around Content
:tryany
set "L=%P%"
set "P=%L%" & call :trydir
set "P=%L%\Content" & call :trydir
set "P=%L%\.." & call :trydir
set "P=%L%\..\.." & call :trydir
set "P=%L%\..\..\.." & call :trydir
exit /b
:trydir
if defined GAME exit /b
for %%I in ("%P%") do set "P=%%~fI"
if not exist "%P%\Engine\" exit /b
rem Kingdom Come: Deliverance II has the same folders and the same KingdomCome.exe.
if exist "%P%\Data\Levels\trosecko\" exit /b
set "T=%P%"
if /i "%T:~-8%"=="\Content" set "T=%T:~0,-8%"
if /i "%T:~-12%"=="Deliverance2" exit /b
if /i "%T:~-13%"=="Deliverance 2" exit /b
if /i "%T:~-13%"=="DeliveranceII" exit /b
if /i "%T:~-14%"=="Deliverance II" exit /b
rem More than one: the known names win, Epic's first (some players have a copy of it named Win64, but Epic starts its
rem own), then Win64; the others are backups such as "Win64 - Copy".
if exist "%P%\Bin\Win64MasterMasterEpicPGO\KingdomCome.exe" set "B=%P%\Bin\Win64MasterMasterEpicPGO"
if not defined B if exist "%P%\Bin\Win64\KingdomCome.exe" set "B=%P%\Bin\Win64"
if not defined B for /d %%V in ("%P%\Bin\*") do if exist "%%~fV\KingdomCome.exe" set "B=%%~fV"
if defined B set "GAME=%P%"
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
if defined ARG (set "P=%ARG%" & call :tryany)
exit /b
