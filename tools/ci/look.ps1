# the app opened on the runner (no account, a data folder of its own), its pages drawn to out\*.png
$ErrorActionPreference = 'Stop'
$root = (Get-Location).Path
function Look($name, $frames, $vars) {
  $d = "$root\out\data-$name"; New-Item -ItemType Directory -Force $d | Out-Null
  $shots = ($frames | % { "${_}:$($root -replace '\\','/')/out/$name-$_.png" }) -join ','
  $e = @{ LOCALAPPDATA = $d; SB_SKIP_LOGIN = '1'; SB_WINDOW = '1280x720'; SB_LANG = 'it'; SB_SHOTS = $shots }
  foreach ($k in $vars.Keys) { $e[$k] = $vars[$k] }
  $e.GetEnumerator() | % { Set-Item "env:$($_.Key)" $_.Value }
  $p = Start-Process "$root\build\win\stremioorigin.exe" -PassThru -WorkingDirectory "$root\build\win" -RedirectStandardError "$root\out\$name.log" -RedirectStandardOutput "$root\out\$name.txt"
  $last = "$root\out\$name-$($frames[-1]).png"; $t = 0
  while (!(Test-Path $last) -and !$p.HasExited -and $t -lt 150) { Start-Sleep 1; $t++ }
  Start-Sleep 2
  "${name}: $(if ($p.HasExited) { "ended by itself, code $($p.ExitCode)" } else { 'running' }) after $t s, pictures: $((Get-ChildItem "$root\out\$name-*.png").Count)"
  if (!$p.HasExited) { Stop-Process -Id $p.Id -Force; Start-Sleep 1 }
  Remove-Item -Recurse -Force $d
  $e.Keys | ? { $_ -ne 'LOCALAPPDATA' } | % { Remove-Item "env:$_" -ErrorAction SilentlyContinue }
}
Look 'home' @(400, 900) @{}
Look 'discover' @(500, 800) @{ SB_OPEN = 'disc' }
Look 'calendar' @(500) @{ SB_OPEN = 'cal' }
Look 'library' @(400) @{ SB_OPEN = 'lib' }
Look 'downloads' @(400) @{ SB_OPEN = 'dl' }
Look 'title' @(700) @{ SB_OPEN = 'detail:movie:tt1375666' }
Look 'series' @(700) @{ SB_OPEN = 'detail:series:tt0903747' }
Look 'search' @(500) @{ SB_OPEN = 'search:dune' }
Look 'settings' @(400) @{ SB_OPEN = 'settings:' }
