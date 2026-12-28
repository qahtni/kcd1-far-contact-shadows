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
  $g = "$T\unk"; Game $g 'Bin\SomethingNew'; Run $In $g; Check 'unknown folder name' ($RC -eq 0 -and (Test-Path "$g\Bin\SomethingNew\$asi"))
  foreach ($s in 'Bin', 'Bin\Win64', 'Bin\Win64\KingdomCome.exe') { $g = "$T\d" + $s.Length; Game $g; Run $In "$g\$s"; Check "dragged $s" ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi")) }
  $g = "$T\Kingdom Come- Deliverance"; Game "$g\Content"; Run $In $g; Check 'Xbox folder (Content inside)' ($RC -eq 0 -and (Test-Path "$g\Content\Bin\Win64\$asi"))
  }
  if ($Part -ne 'install') {
  'Search:'
  $Pk2 = "$T\pkg"; Copy-Item -Recurse $Pkg $Pk2; $b = [IO.File]::ReadAllText("$Pk2\Install-Windows.bat")
  $b = $b.Replace('HKCU\Software\Valve\Steam', 'HKCU\Software\FCSInstallTest\Steam').Replace('%ProgramFiles(x86)%', "$T\none").Replace('%ProgramFiles%', "$T\none").Replace('HKLM\SOFTWARE\WOW6432Node\GOG.com\Games', 'HKCU\Software\FCSInstallTest\GOG').Replace('HKLM\SOFTWARE\GOG.com\Games', 'HKCU\Software\FCSInstallTest\GOG2').Replace('%ProgramData%', "$T\pd").Replace('%%D:\%%~X', "$T\%%D\%%~X")
  [IO.File]::WriteAllText("$Pk2\Install-Windows.bat", $b); $In2 = "$Pk2\Install-Windows.bat"
  Run $In2; Check 'nothing installed: asks, then says so' ($RC -eq 1 -and $Out -match 'Where is it installed')
  $g = "$T\Xb"; New-Item -ItemType Directory "$T\E" | Out-Null; Game "$T\E\XboxGames\Kingdom Come- Deliverance\Content"; Run $In2; Check 'Xbox app' ($RC -eq 0 -and (Test-Path "$T\E\XboxGames\Kingdom Come- Deliverance\Content\Bin\Win64\$asi"))
  $g = "$T\Epic Games\KCD, 1 & 2"; Game $g 'Bin\Win64MasterMasterEpicPGO'; $m = "$T\pd\Epic\EpicGamesLauncher\Data\Manifests"; New-Item -ItemType Directory -Force $m | Out-Null
  Set-Content "$m\AA.item" "{`r`n`t`"DisplayName`": `"Other`",`r`n`t`"InstallLocation`": `"C:\\Nope`",`r`n}"
  $g = "$T\Epic Games\KCD"; Game $g 'Bin\Win64MasterMasterEpicPGO'
  Set-Content "$m\BB.item" "{`r`n`t`"ManifestLocation`": `"C:\\x`",`r`n`t`"InstallLocation`": `"$($g.Replace('\','\\'))`",`r`n`t`"AppName`": `"Eel`"`r`n}"
  Run $In2; Check 'Epic manifest' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64MasterMasterEpicPGO\$asi"))
  $g = "$T\GOG Games\Kingdom Come Deliverance"; Game $g; New-Item -Force "$K\GOG\111", "$K\GOG\1719198803" | Out-Null
  New-ItemProperty "$K\GOG\111" path -Value 'C:\Some Game' | Out-Null; New-ItemProperty "$K\GOG\1719198803" path -Value $g | Out-Null; New-ItemProperty "$K\GOG\1719198803" exe -Value "$g\x.exe" | Out-Null
  Run $In2; Check 'GOG registry' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi"))
  $g = "$T\Lib 2\steamapps\common\KingdomComeDeliverance"; Game $g; New-Item -ItemType Directory -Force "$T\Steam\steamapps" | Out-Null; New-Item -Force "$K\Steam" | Out-Null; New-ItemProperty "$K\Steam" SteamPath -Value "$T\Steam".Replace('\', '/') | Out-Null
  Set-Content "$T\Steam\steamapps\libraryfolders.vdf" "`"libraryfolders`"`r`n{`r`n`t`"1`"`r`n`t{`r`n`t`t`"path`"`t`t`"$("$T\Lib 2".Replace('\','\\'))`"`r`n`t}`r`n}"
  Run $In2; Check 'Steam library' ($RC -eq 0 -and (Test-Path "$g\Bin\Win64\$asi"))
  }
} finally { Remove-Item -Recurse -Force $T -ErrorAction SilentlyContinue; Remove-Item -Recurse -Force $K -ErrorAction SilentlyContinue }
"$script:P passed, $script:F failed"
