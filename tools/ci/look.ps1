# the app opened on the runner (no account, a data folder of its own), its pages drawn to out\*.png
$ErrorActionPreference = 'Stop'
$root = (Get-Location).Path; $data = "$root\look-data"; $sl = $root -replace '\\', '/'
New-Item -ItemType Directory -Force $data | Out-Null
function Look($name, $frames, $vars) {
  $shots = ($frames | % { "${_}:$sl/out/$name-$_.png" }) -join ','
  $e = @{ LOCALAPPDATA = $data; SB_SKIP_LOGIN = '1'; SB_WINDOW = '1280x720'; SB_LANG = 'it'; SB_SHOTS = $shots }
  foreach ($k in $vars.Keys) { $e[$k] = $vars[$k] }
  $e.GetEnumerator() | % { Set-Item "env:$($_.Key)" $_.Value }
  $p = Start-Process "$root\build\win\stremioorigin.exe" -PassThru -WorkingDirectory "$root\build\win" -RedirectStandardError "$root\out\$name.log" -RedirectStandardOutput "$root\out\$name.txt"
  $last = "$root\out\$name-$($frames[-1]).png"; $t = 0
  while (!(Test-Path $last) -and !$p.HasExited -and $t -lt 150) { Start-Sleep 1; $t++ }
  Start-Sleep 2
  "${name}: $(if ($p.HasExited) { "ended by itself, code $($p.ExitCode)" } else { 'running' }) after $t s, pictures: $((Get-ChildItem "$root\out\$name-*.png").Count)" | Tee-Object -Append "$root\out\look.txt"
  if (!$p.HasExited) { Stop-Process -Id $p.Id -Force; Start-Sleep 1 }
  $e.Keys | ? { $_ -ne 'LOCALAPPDATA' } | % { Remove-Item "env:$_" -ErrorAction SilentlyContinue }
}
Look 'welcome' @(300, 500) @{ SB_SCRIPT = '360:back' } # the guide, left: not shown again after
Look 'home' @(700, 1100) @{ SB_SUPPORTCARD = '1'; SB_SCRIPT = '500:down,540:ok' } # the support card: put away for good
Look 'catalogs' @(700) @{ SB_OPEN = 'cats' }
Look 'discover' @(700, 1000) @{ SB_OPEN = 'disc' }
Look 'calendar' @(600) @{ SB_OPEN = 'cal' }
Look 'library' @(500) @{ SB_OPEN = 'lib' }
Look 'downloads' @(500) @{ SB_OPEN = 'dl' }
Look 'title' @(900) @{ SB_OPEN = 'detail:movie:tt1375666' }
Look 'series' @(900) @{ SB_OPEN = 'detail:series:tt0903747' }
Look 'menu' @(500) @{ SB_OPEN = 'menu:movie:tt1375666:Inception' }
Look 'night' @(600, 700) @{ SB_OPEN = 'night:tt1375666:Inception,tt0816692:Interstellar,tt1160419:Dune'; SB_SCRIPT = '620:up,640:up,660:ok' }
Look 'search' @(700) @{ SB_OPEN = 'search:dune' }
Look 'settings' @(500, 800) @{ SB_OPEN = 'settings:'; SB_SCRIPT = '520:down,540:down,560:down,580:right' }
# a film of our own (a test card, two sounds, two languages of subtitles), from a server that answers in parts as the real ones
$ff = (Get-Command ffmpeg -ErrorAction SilentlyContinue).Source; if (!$ff) { $ff = 'C:\msys64\ucrt64\bin\ffmpeg.exe' }
if (Test-Path $ff) {
  $w = "$root\look-film"; New-Item -ItemType Directory -Force $w | Out-Null
  foreach ($l in 'it', 'en') { $s = ''; for ($i = 0; $i -lt 100; $i++) { $a = [TimeSpan]::FromSeconds($i * 3); $b = $a.Add([TimeSpan]::FromSeconds(2.8)); $s += "$($i + 1)`n$($a.ToString('hh\:mm\:ss')),000 --> $($b.ToString('hh\:mm\:ss')),800`n$(if ($l -eq 'it') { "Battuta numero $i" } else { "Line number $i" })`n`n" }; [IO.File]::WriteAllText("$w\$l.srt", $s) }
  & $ff -v error -y -f lavfi -i "testsrc2=s=1280x720:r=24:d=300" -f lavfi -i "sine=440:d=300,volume=0.05" -f lavfi -i "sine=660:d=300,volume=0.05" -i "$w\it.srt" -i "$w\en.srt" -map 0 -map 1 -map 2 -map 3 -map 4 -c:v libx264 -preset ultrafast -crf 30 -g 48 -c:a aac -c:s srt -metadata:s:a:0 language=ita -metadata:s:a:1 language=eng -metadata:s:s:0 language=ita -metadata:s:s:1 language=eng "$w\film.mkv"
  # the whole film, small, to take home: for what wants jumps and time
  & $ff -v error -y -i "$w\film.mkv" -map 0 -vf scale=640:360 -c:v libx264 -preset veryfast -crf 34 -g 48 -c:a copy -c:s copy "$root\out\lungo.mkv"
  # two short ones to take home (the same card, its sound low): plain, and HDR10
  & $ff -v error -y -t 60 -i "$w\film.mkv" -map 0 -c copy "$root\out\prova.mkv"
  & $ff -v error -y -f lavfi -i "testsrc2=s=1920x1080:r=24:d=30" -f lavfi -i "sine=440:d=30" -af "volume=0.05" -pix_fmt yuv420p10le -c:v libx265 -preset ultrafast -crf 32 -x265-params "log-level=error:hdr10=1:repeat-headers=1:colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc:master-display=G(13250,34500)B(7500,3000)R(34000,16000)WP(15635,16450)L(10000000,50):max-cll=1000,400" -color_primaries bt2020 -color_trc smpte2084 -colorspace bt2020nc -c:a aac "$root\out\prova-hdr10.mkv"
  $srv = Start-Process python -ArgumentList "-I", "$root\tools\ci\serve.py", $w, '8765' -PassThru -WindowStyle Hidden
  $film = @{ SB_PLAY = 'http://127.0.0.1:8765/film.mkv'; SB_PLAY_TITLE = 'Prova 1080p' }
  try {
    Look 'player' @(700, 900) ($film + @{ SB_SCRIPT = '640:down' })
    Look 'left' @(900) ($film + @{ SB_SCRIPT = '640:back,680:back,720:back' }) # out of the film: the page again
    Look 'said' @(900, 1000) ($film + @{ SB_SCRIPT = '860:chdown' })
    Look 'line' @(760, 900) ($film + @{ SB_SCRIPT = '700:chup,820:left,830:left' })
    Look 'menus' @(700, 800) ($film + @{ SB_SCRIPT = '600:down,610:right,620:right,630:right,640:ok,740:back,750:right,760:right,770:right,780:ok' })
    python -I "$root\tools\ci\addon.py" "$data\StremioOrigin\state.json" 8765 | Tee-Object -Append "$root\out\look.txt"
    Look 'sources' @(600, 700, 800, 900) @{ SB_OPEN = 'streams:movie:tt1375666:Inception'; SB_SCRIPT = '620:up,640:ok,720:right,740:right,760:ok,820:right,840:ok' }
    Look 'folders' @(700, 1000) @{ SB_OPEN = 'disc' }
  } finally { Stop-Process -Id $srv.Id -Force }
} else { 'no ffmpeg: no film' | Tee-Object -Append "$root\out\look.txt" }
