# Tests for Install-/Uninstall-Windows.bat against fake game folders in a temp folder.
#   powershell -ExecutionPolicy Bypass -File test_windows_install.ps1 BUILT_FOLDER [install|search]
# The two parts are independent and can run at the same time.
# No real game is touched: the search is tested on a copy of the script that looks in test places only
# (its Steam and GOG registry keys and ProgramData are replaced), the rest gets the fake folder as argument.
param([string]$Pkg, [string]$Part = 'all')
$ErrorActionPreference = 'Stop'; $script:P = 0; $script:F = 0
$T = Join-Path $env:TEMP ('fcs-test-' + [guid]::NewGuid().ToString('N').Substring(0, 8)); New-Item -ItemType Directory $T | Out-Null
$K = 'HKCU:\Software\FCSInstallTest'
function Check($n, $c) { if ($c) { $script:P++; "  ok   $n" } else { $script:F++; "  FAIL $n"; ($script:Out -split "`r?`n" | Select-Object -Last 14 | ForEach-Object { "       | $_" }) } }
function Game($d, $bin = 'Bin\Win64', $cache = 226389373) {
  New-Item -ItemType Directory -Force "$d\$bin", "$d\Engine", "$d\Data" | Out-Null; Set-Content "$d\$bin\KingdomCome.exe" x
  if ($cache) { Sparse "$d\Engine\shadercache.pak" $cache }
}
function Sparse($f, $n) { cmd /c "fsutil file createnew `"$f`" $n >nul" }
function Run($bat, $arg) {   # through a small batch file: PowerShell's own quoting breaks on such paths
  $a = if ($arg) { " `"$arg`"" } else { '' }
  Set-Content "$T\run.bat" "@cmd /c `"`"$bat`"$a`" <nul >`"$T\out.txt`" 2>&1"; & "$T\run.bat"; $script:RC = $LASTEXITCODE; $script:Out = [IO.File]::ReadAllText("$T\out.txt")
}
function Size($f) { if (Test-Path $f) { (Get-Item $f).Length } else { -1 } }
try {
  $In = "$Pkg\Install-Windows.bat"; $asi = 'KCDFarContactShadows.asi'
  if ($Part -ne 'search') {
  'Install and uninstall:'
  $g = "$T\a b (x86)\KCD"; Game $g; Run $In $g
  Check 'installs' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi") -and (Test-Path "$g\Bin\Win64\version.dll") -and (Test-Path "$g\Bin\Win64\dinput8.dll") -and (Test-Path "$g\Mods\FarContactShadows\Data\FarContactShadows.pak"))
  Check 'shader cache untouched' ((Size "$g\Engine\shadercache.pak") -eq 226389373 -and -not (Test-Path "$g\Engine\shadercache.pak.original"))
  Run "$g\FarContactShadows-Uninstall.bat"
  Check 'uninstall from the game folder removes everything' (-not (Test-Path "$g\Bin\Win64\$asi") -and -not (Test-Path "$g\Bin\Win64\version.dll") -and -not (Test-Path "$g\Bin\Win64\dinput8.dll") -and -not (Test-Path "$g\Mods\FarContactShadows") -and -not (Test-Path "$g\FarContactShadows-Uninstall.bat"))
  Set-Content "$g\Bin\Win64\Other.asi" x; Set-Content "$g\Bin\Win64\dinput8.dll" other; Set-Content "$g\Mods\mod_order.txt" "A`r`nB"; Run $In $g
  Check 'mod_order.txt gets the line, foreign dinput8.dll kept' ($RC -eq 0 -and ((Get-Content "$g\Mods\mod_order.txt") -join ',') -eq 'A,B,FarContactShadows' -and (Get-Content "$g\Bin\Win64\dinput8.dll") -eq 'other')
  Run "$Pkg\Uninstall-Windows.bat" $g
  Check 'uninstall leaves the loader for another plugin' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\version.dll") -and ((Get-Content "$g\Mods\mod_order.txt") -join ',') -eq 'A,B')
  $g = "$T\lf"; Game $g; New-Item -ItemType Directory "$g\Mods" | Out-Null; [IO.File]::WriteAllText("$g\Mods\mod_order.txt", "A & B (x)`nFarContactShadows`nC"); Run $In $g
  Check 'mod_order.txt with Linux line ends: listed once' ($RC -eq 0 -and @((Get-Content "$g\Mods\mod_order.txt") -eq 'FarContactShadows').Count -eq 1)
  Run "$g\FarContactShadows-Uninstall.bat"; Check '  and the uninstaller takes only its own line out' (((Get-Content "$g\Mods\mod_order.txt") -join ',') -eq 'A & B (x),C')
  $g = "$T\two"; Game $g; New-Item -ItemType Directory -Force "$g\Mods\Old one\Data" | Out-Null; Set-Content "$g\Mods\Old one\Data\FarContactShadows.pak" old; Copy-Item -Recurse $Pkg "$g\Mods\FCS new"; Run "$g\Mods\FCS new\Install-Windows.bat" $g
  Check 'unpacked in Mods next to an older copy: refuses and names it' ($RC -eq 1 -and $Out -match 'Mods\\Old one' -and -not (Test-Path "$g\Bin\Win64\$asi"))
  Remove-Item -Recurse "$g\Mods\Old one"; Run "$g\Mods\FCS new\Install-Windows.bat" $g; Check '  without the older copy: installs' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi"))
  'Update from 1.0.2:'
  $g = "$T\old"; Game $g 'Bin\Win64' 226262161; Sparse "$g\Engine\shadercache.pak.original" 226389373; Run $In $g
  Check 'original cache back' ($RC -eq 0 -and (Size "$g\Engine\shadercache.pak") -eq 226389373 -and -not (Test-Path "$g\Engine\shadercache.pak.original"))
  $g = "$T\old2"; Game $g 'Bin\Win64' 226262161; Run $In $g; Check 'backup gone: installs and warns' ($RC -eq 0 -and $Out -match 'Verify integrity')
  Run "$Pkg\Uninstall-Windows.bat" $g; Check 'backup gone: uninstall refuses' ($RC -eq 1 -and (Test-Path "$g\Mods\FarContactShadows"))
  $g = "$T\new"; Game $g 'Bin\Win64' 1000; Run $In $g; Check 'unknown shader cache (other game version): installs, leaves it' ($RC -eq 0 -and (Size "$g\Engine\shadercache.pak") -eq 1000)
  'Dragged folders:'
  $g = "$T\epic1"; Game $g 'Bin\Win64MasterMasterEpicPGO'; Run $In $g; Check 'Epic folder name' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64MasterMasterEpicPGO\$asi"))
  $g = "$T\epic2"; Game $g 'Bin\Win64MasterMasterEpicPGO'; Game $g; Run $In $g; Check 'Epic with a copy named Win64: the real folder' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64MasterMasterEpicPGO\$asi") -and -not (Test-Path "$g\Bin\Win64\$asi"))
  $g = "$T\bak"; Game $g; Game $g 'Bin\Win64 - Copy'; Game $g 'Bin\A backup'; Run $In $g; Check 'Win64 with backups next to it' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi") -and -not (Test-Path "$g\Bin\Win64 - Copy\$asi"))
  $g = "$T\ro"; Game $g; Run $In $g; $lock = [IO.File]::Open("$g\Bin\Win64\version.dll", 'Open', 'Read', 'Read'); Run "$Pkg\Uninstall-Windows.bat" $g; $lock.Close()
  Check 'uninstall with a locked loader: says so' ($RC -eq 1 -and $Out -match 'could not delete' -and $Out -notmatch 'Done\.')
  Copy-Item -Recurse $Pkg "$T\100% mods"; $g = "$T\pc"; Game $g; Run "$T\100%% mods\Install-Windows.bat" $g; Check 'extracted to a folder with a percent sign' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi"))
  $g = "$T\deep"; Game $g; Run $In $g; New-Item -ItemType Directory "$g\Bin\Win64\plugins\sub" | Out-Null; Set-Content "$g\Bin\Win64\plugins\sub\Other.asi" x; Run "$Pkg\Uninstall-Windows.bat" $g
  Check 'plugin two folders below: loader stays' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\version.dll") -and -not (Test-Path "$g\Bin\Win64\$asi"))
  $g = "$T\scr"; Game $g; Run $In $g; New-Item -ItemType Directory "$g\Bin\Win64\scripts" | Out-Null; Set-Content "$g\Bin\Win64\scripts\Other.asi" x; Run "$Pkg\Uninstall-Windows.bat" $g
  Check 'plugin only in scripts: loader stays' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\version.dll"))
  $g = "$T\in"; Game $g; Copy-Item -Recurse $Pkg "$g\FCS-2.1"; Run "$g\FCS-2.1\Install-Windows.bat"; Check 'extracted into the game folder: this copy' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi"))
  $g = "$T\K$([char]0xF6)nigreich $([char]0x416)"; Game $g; Copy-Item -Recurse $Pkg "$g\FCS"; Push-Location $g; Run 'FCS\Install-Windows.bat'; Check 'folder with other letters: installs' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi"))
  Set-Content "$g\Mods\vortex.deployment.json" '{"files":[{"relPath":"FarContactShadows\\Data\\FarContactShadows.pak"}]}'; Run 'FCS\Install-Windows.bat'; Check '  from Vortex: left as it is' ($RC -eq 0 -and $Out -match 'already in place')
  Run 'FCS\Uninstall-Windows.bat'; Pop-Location; Check '  from Vortex: the uninstaller leaves the files to Vortex' ((Test-Path "$g\Mods\FarContactShadows\Data\FarContactShadows.pak") -and $Out -match 'installed by Vortex')
  $g = "$T\pack"; Game $g; New-Item -ItemType Directory "$g\Mods\A & 100%PATH% B\Data" | Out-Null; $m = "$g\Mods\A & 100%PATH% B"; Set-Content "$m\Data\FarContactShadows.pak" old; Set-Content "$m\Data\Other.pak" mine; Set-Content "$m\mod.manifest" '<name>My pack</name>'; Set-Content "$m\README.txt" notes; Set-Content "$g\Mods\mod_order.txt" 'B'; Run $In $g
  Check 'several mods in one folder, & and % in its name: only the pak is replaced' ($RC -eq 0 -and (Size "$m\Data\FarContactShadows.pak") -eq (Size "$Pkg\Data\FarContactShadows.pak") -and (Get-Content "$m\mod.manifest") -match 'My pack' -and (Get-Content "$m\README.txt") -eq 'notes' -and ((Get-Content "$g\Mods\mod_order.txt") -join ',') -eq 'B,A & 100%PATH% B')
  Run "$Pkg\Uninstall-Windows.bat" $g; Check '  and the uninstaller leaves the rest' ($RC -eq 0 -and -not (Test-Path "$m\Data\FarContactShadows.pak") -and (Get-Content "$m\Data\Other.pak") -eq 'mine' -and (Get-Content "$m\README.txt") -eq 'notes')
  $g = "$T\pack2"; Game $g; New-Item -ItemType Directory "$g\Mods" | Out-Null; Copy-Item -Recurse $Pkg "$g\Mods\Pack"; Set-Content "$g\Mods\Pack\mod.manifest" '<name>My pack</name>'; Set-Content "$g\Mods\Pack\install\shadercache_fcs.pak" x; Run "$Pkg\Uninstall-Windows.bat" $g
  Check "  another mod's installer files in a shared folder stay" ($RC -eq 0 -and -not (Test-Path "$g\Mods\Pack\install\KCDFarContactShadows.asi") -and -not (Test-Path "$g\Mods\Pack\install\shadercache_fcs.pak") -and (Test-Path "$g\Mods\Pack\Uninstall-Windows.bat") -and (Test-Path "$g\Mods\Pack\install\version.dll"))
  $g = "$T\100% Games\A & B"; Game $g; Set-Content "$g\Bin\Win64\dinput8.dll" other; Copy-Item -Recurse $Pkg "$g\FCS"; Push-Location "$g\FCS"; Run '.\Install-Windows.bat'; Pop-Location
  Check 'game folder with % and &: found, foreign dinput8.dll kept' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi") -and (Get-Content "$g\Bin\Win64\dinput8.dll") -eq 'other')
  Push-Location $g; Run '.\FarContactShadows-Uninstall.bat'; Pop-Location; Check '  and uninstalled again' ($RC -eq 0 -and -not (Test-Path "$g\Bin\Win64\$asi") -and -not (Test-Path "$g\Bin\Win64\version.dll") -and (Test-Path "$g\Bin\Win64\dinput8.dll"))
  $g = "$T\same"; Game $g; $o = [IO.File]::ReadAllBytes("$Pkg\install\version.dll"); $o[5000] = $o[5000] -bxor 1; [IO.File]::WriteAllBytes("$g\Bin\Win64\version.dll", $o); Run $In $g
  Check 'another loader of the same size: left alone' ($RC -eq 0 -and [IO.File]::ReadAllBytes("$g\Bin\Win64\version.dll")[5000] -eq $o[5000])
  $g = "$T\own"; Game $g; Run $In $g; Remove-Item "$g\Bin\Win64\KingdomCome.exe"; Run "$g\FarContactShadows-Uninstall.bat"
  Check "game gone from the uninstaller's own folder: it searches no other copy" ($RC -eq 1 -and $Out -match 'No Kingdom Come' -and (Test-Path "$g\Bin\Win64\$asi"))
  $g = "$T\hard"; Game $g; New-Item -ItemType Directory "$g\store", "$g\Mods\FarContactShadows\Data" | Out-Null; 'a', 'b' | ForEach-Object { Set-Content "$g\store\$_" mine }
  New-Item -ItemType HardLink -Path "$g\Bin\Win64\$asi" -Value "$g\store\a" | Out-Null; New-Item -ItemType HardLink -Path "$g\Mods\FarContactShadows\Data\FarContactShadows.pak" -Value "$g\store\b" | Out-Null; Run $In $g
  Check 'links to files elsewhere are replaced, not written through' ($RC -eq 0 -and (Get-Content "$g\store\a") -eq 'mine' -and (Get-Content "$g\store\b") -eq 'mine' -and (Size "$g\Bin\Win64\$asi") -eq (Size "$Pkg\install\$asi") -and (Size "$g\Mods\FarContactShadows\Data\FarContactShadows.pak") -eq (Size "$Pkg\Data\FarContactShadows.pak"))
  $g = "$T\olock"; Game $g; New-Item -ItemType Directory "$g\Mods" | Out-Null; Set-Content "$g\Mods\mod_order.txt" "A`r`nB"; $lock = [IO.File]::Open("$g\Mods\mod_order.txt", 'Open', 'Read', 'Delete'); Run $In $g; $r1 = $RC; $lock.Close()
  Check 'mod_order.txt cannot be read: the installer stops, the list stays' ($r1 -eq 1 -and ((Get-Content "$g\Mods\mod_order.txt") -join ',') -eq 'A,B')
  Run $In $g; $lock = [IO.File]::Open("$g\Mods\mod_order.txt", 'Open', 'Read', 'Delete'); Run "$Pkg\Uninstall-Windows.bat" $g; $lock.Close()
  Check '  and the uninstaller leaves it, too' ($Out -match 'could not be read' -and ((Get-Content "$g\Mods\mod_order.txt") -join ',') -eq 'A,B,FarContactShadows')
  $g = "$T\inmods"; Game $g; New-Item -ItemType Directory "$g\Mods" | Out-Null; Copy-Item -Recurse $Pkg "$g\Mods\FCS"; Set-Content "$g\Mods\mod_order.txt" "FCS`r`nB"; Run "$g\Mods\FCS\Install-Windows.bat"; Run "$g\Mods\FCS\Uninstall-Windows.bat"; Start-Sleep 1
  Check 'installed and removed from inside Mods: folder gone' (-not (Test-Path "$g\Mods\FCS") -and (Get-Content "$g\Mods\mod_order.txt") -eq 'B')
  $g = "$T\unk"; Game $g 'Bin\SomethingNew'; Run $In $g; Check 'unknown folder name' ($RC -eq 0 -and (Test-Path "$g\Bin\SomethingNew\$asi"))
  foreach ($s in 'Bin', 'Bin\Win64', 'Bin\Win64\KingdomCome.exe') { $g = "$T\d" + $s.Length; Game $g; Run $In "$g\$s"; Check "dragged $s" ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi")) }
  $g = "$T\Kingdom Come- Deliverance"; Game "$g\Content"; Run $In $g; Check 'Xbox folder (Content inside)' ($RC -eq 0 -and (Test-Path "$g\Content\Bin\Win64\$asi"))
  }
  if ($Part -ne 'install') {
  'Search:'
  $Pk2 = "$T\pkg"; Copy-Item -Recurse $Pkg $Pk2; $b = [IO.File]::ReadAllText("$Pk2\Install-Windows.bat")
  $b = $b.Replace('HKCU\Software\Valve\Steam', 'HKCU\Software\FCSInstallTest\Steam').Replace('HKLM\SOFTWARE\WOW6432Node\Valve\Steam', 'HKCU\Software\FCSInstallTest\SteamHKLM').Replace('%ProgramFiles(x86)%', "$T\none").Replace('%ProgramFiles%', "$T\none").Replace('HKLM\SOFTWARE\WOW6432Node\GOG.com\Games', 'HKCU\Software\FCSInstallTest\GOG').Replace('HKLM\SOFTWARE\GOG.com\Games', 'HKCU\Software\FCSInstallTest\GOG2').Replace('%ProgramData%', "$T\pd").Replace('%%D:\%%~X', "$T\%%D\%%~X")
  [IO.File]::WriteAllText("$Pk2\Install-Windows.bat", $b); $In2 = "$Pk2\Install-Windows.bat"
  Run $In2; Check 'nothing installed: asks, then says so' ($RC -eq 1 -and $Out -match 'Where is it installed')
  $g = "$T\Xb"; New-Item -ItemType Directory "$T\E" | Out-Null; Game "$T\E\XboxGames\Kingdom Come- Deliverance\Content"; Run $In2; Check 'Xbox app' ($RC -eq 0 -and (Test-Path "$T\E\XboxGames\Kingdom Come- Deliverance\Content\Bin\Win64\$asi"))
  $g = "$T\Epic Games\KCD, 1 & 2"; Game $g 'Bin\Win64MasterMasterEpicPGO'; $m = "$T\pd\Epic\EpicGamesLauncher\Data\Manifests"; New-Item -ItemType Directory -Force $m | Out-Null
  Set-Content "$m\AA.item" "{`r`n`t`"DisplayName`": `"Other`",`r`n`t`"InstallLocation`": `"C:\\Nope`",`r`n}"
  $g2 = "$T\Epic Games\KingdomComeDeliverance2"; Game $g2 'Bin\Win64MasterMasterEpicPGO'; Set-Content "$m\AB.item" "{`r`n`t`"InstallLocation`": `"$($g2.Replace('\','\\'))`",`r`n}"
  Run $In2 $g2; Check 'Kingdom Come 2 as argument: refuses' ($RC -eq 1 -and -not (Test-Path "$g2\Mods"))
  New-Item -ItemType Directory "$T\leer" | Out-Null; Run $In2 "$T\leer"; Check 'wrong folder as argument: refuses, does not take another copy' ($RC -eq 1 -and $Out -match 'in that folder')
  Set-Content "$m\BB.item" "{`r`n`t`"ManifestLocation`": `"C:\\x`",`r`n`t`"InstallLocation`": `"$($g.Replace('\','\\'))`",`r`n`t`"AppName`": `"Eel`"`r`n}"
  Run $In2; Check 'Epic manifest, comma and & in the path, Kingdom Come 2 next to it' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64MasterMasterEpicPGO\$asi"))
  $g = "$T\GOG Games\Kingdom Come Deliverance"; Game $g; New-Item -Force "$K\GOG\111", "$K\GOG\1719198803" | Out-Null
  New-ItemProperty "$K\GOG\111" path -Value 'C:\Some Game' | Out-Null; New-ItemProperty "$K\GOG\1719198803" path -Value $g | Out-Null; New-ItemProperty "$K\GOG\1719198803" exe -Value "$g\x.exe" | Out-Null
  Run $In2; Check 'GOG registry' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi"))
  $g = "$T\Lib 2\steamapps\common\KingdomComeDeliverance"; Game $g; New-Item -ItemType Directory -Force "$T\Steam\steamapps" | Out-Null; New-Item -Force "$K\Steam" | Out-Null; New-ItemProperty "$K\Steam" SteamPath -Value "$T\Steam".Replace('\', '/') | Out-Null
  Set-Content "$T\Steam\steamapps\libraryfolders.vdf" "`"libraryfolders`"`r`n{`r`n`t`"1`"`r`n`t{`r`n`t`t`"path`"`t`t`"$("$T\Lib 2".Replace('\','\\'))`"`r`n`t}`r`n}"
  Run $In2; Check 'Steam library' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi"))
  Remove-Item "$g\Bin\Win64\$asi"; Remove-Item -Recurse "$K\Steam"; New-Item -Force "$K\SteamHKLM" | Out-Null; New-ItemProperty "$K\SteamHKLM" InstallPath -Value "$T\Steam" | Out-Null
  Run $In2; Check 'Steam library, administrator with another account' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi"))
  }
} finally { Remove-Item -Recurse -Force $T -ErrorAction SilentlyContinue; Remove-Item -Recurse -Force $K -ErrorAction SilentlyContinue }
"$script:P passed, $script:F failed"
