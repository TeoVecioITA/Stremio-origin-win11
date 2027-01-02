$base = '263fe55d16642230078b6b0608f65b0f5badf6fc'
$F = 'http://127.0.0.1:8765/film.mkv'; $movie = @{ SB_PLAY = $F; SB_PLAY_TYPE = 'movie'; SB_PLAY_ID = 'tt1254207'; SB_PLAY_VID = 'tt1254207'; SB_PLAY_TITLE = 'Big Buck Bunny' }
$ep = @{ SB_PLAY = $F; SB_PLAY_TYPE = 'series'; SB_PLAY_ID = 'tt0903747'; SB_PLAY_VID = 'tt0903747:1:3'; SB_PLAY_TITLE = 'Breaking Bad' }
$epAddon = @{ SB_PLAY_FROM = 'Example'; SB_PLAY_TYPE = 'series'; SB_PLAY_ID = 'tt0903747'; SB_PLAY_VID = 'tt0903747:1:3' }
$mAddon = @{ SB_PLAY_FROM = 'Example'; SB_PLAY_TYPE = 'movie'; SB_PLAY_ID = 'tt1254207'; SB_PLAY_VID = 'tt1254207' }
switch ($group) {
  'five' {
    $app = "$root\keep\win-discord"; Shot 'discord-settings' @(500, 620) @{ SB_OPEN = 'settings:Discord:discordOn=true' } @{}
    Shot 'discord-logout' @(620) @{ SB_OPEN = 'settings:About'; SB_SCRIPT = '480:left,520:down' } @{}
    $app = "$root\keep\win-profiles-sync"; Shot 'logout-before' @(620) @{ SB_OPEN = 'settings:About'; SB_SCRIPT = '480:left,520:down' } @{}
    Shot 'sync' @(620) @{ SB_OPEN = 'settings:Profiles' } @{}
    $app = "$root\keep\win-settings-log-out"; Shot 'logout-after' @(620) @{ SB_OPEN = 'settings:About'; SB_SCRIPT = '480:left,520:down' } @{}
  }
  'film' {
    Shot '62-cast' @(760, 860) ($ep + @{ SB_PLAY_BTN = 'cast'; SB_SCRIPT = '640:down,656:down,690:ok' }) @{}
    Shot '62-late' @(1500, 1600) ($ep + @{ SB_PLAY_BTN = 'cast'; SB_SCRIPT = '1380:down,1420:ok' }) @{ recapAfter = 'off' }
    Shot '62-addon' @(760, 860, 1000) ($epAddon + @{ SB_PLAY_BTN = 'cast'; SB_SCRIPT = '640:down,690:ok' }) @{ recapAfter = 'off' }
    $app = "$root\keep\$base"; Shot 'controls-before' @(760, 800, 860) ($mAddon + @{ SB_SCRIPT = '720:ok' }) @{}
  }
  'pages' {
    Shot '49-year' @(760, 1000) @{ SB_OPEN = 'settings:Profiles'; SB_SCRIPT = '520:down,540:down,560:ok,700:left' } @{}
    Shot '65-hide' @(720, 760) @{ SB_OPEN = 'settings:Playback'; SB_SCRIPT = ((0..5 | % { "$(500 + 30 * $_):down" }) -join ',') } @{}
    $u = -join ([char[]](0x5343,0x3068,0x5343,0x5C0B,0x306E,0x795E,0x96A0,0x3057)); $k = -join ([char[]](0xAE30,0xC0DD,0xCDA9)); $more = @{ recentSearch = @($u, $k, (-join ([char[]](0x0E2A,0x0E27,0x0E31,0x0E2A,0x0E14,0x0E35))), (-join ([char[]](0x0645,0x0631,0x062D,0x0628,0x0627)))) }
    Shot 'fonts-recent' @(600) @{ SB_OPEN = 'search:' } $more
    Shot 'fonts-search' @(700, 900) @{ SB_OPEN = "search:$u" } $more
    Shot 'fonts-lists' @(520, 620) @{ SB_OPEN = 'menu:movie:tt1375666:Inception'; SB_SCRIPT = '440:down,460:down,540:ok' } @{ myLists = @(@{ id = '1'; name = $u; items = @() }, @{ id = '2'; name = $k; items = @() }) }
    $app = "$root\keep\win-downloads"; Shot 'downloads' @(500, 620) @{ SB_OPEN = 'settings:Downloads'; SB_SCRIPT = '520:down,540:down,560:down' } @{}
    $app = "$root\keep\win-keyboard-hints"; Shot 'hints' @(500) @{ SB_OPEN = 'settings:Playback' } @{}
    foreach ($g in '0,0', '0,2', '1,0', '1,1', '1,2', '1,3', '2,0', '3,1', '5,0') { Shot "guide-$($g -replace ',', '-')" @(360) @{ SB_GUIDE = '1'; SB_GUIDE_AT = "$g,1.0" } @{} }
  }
  'window' {
    (New-Object -ComObject Shell.Application).MinimizeAll(); Start-Sleep 2; $app = "$root\keep\win-native-window"; $env:SB_SHOTS = ''; $env:LOCALAPPDATA = $data; $env:SB_SKIP_LOGIN = '1'; $env:SB_LANG = 'en'; Copy-Item "$root\seed.json" $st; $env:SB_OPEN = 'detail:movie:tt1375666'
    $p = Start-Process "$app\stremioorigin.exe" -PassThru -WorkingDirectory $app; Start-Sleep 22; $p.Refresh(); $h = $p.MainWindowHandle; Screen "$root\out\window-0.png"
    [K]::Key($h, 0x7A, 0x57, $false); Start-Sleep 3; [K]::MoveWindow($h, 240, 110, 1440, 850, $true) | Out-Null; [K]::SetForegroundWindow($h) | Out-Null; [K]::SetCursorPos(1900, 1000) | Out-Null; Start-Sleep 4; Screen "$root\out\window-1.png"
    [K]::MoveWindow($h, 360, 60, 1100, 950, $true) | Out-Null; Start-Sleep 3; Screen "$root\out\window-2.png"; Stop-Process -Id $p.Id -Force; "window: done" | Out-File "$root\out\list-window.txt"
  }
  'hdr' {
    function Send { try { $t = "$root\send"; Remove-Item -Recurse -Force $t -ErrorAction SilentlyContinue; New-Item -ItemType Directory $t | Out-Null; Copy-Item "$root\out\*" $t; git -C $t init -q; git -C $t checkout -q -b shots-prs-hdr; git -C $t add -A; git -C $t -c user.name=ci -c user.email=ci@users.noreply.github.com commit -qm 'so far'; git -C $t push -qf $env:PUSH shots-prs-hdr } catch { "$_" } }
    Copy-Item "$root\seed.json" $st; $env:LOCALAPPDATA = $data; $env:SB_SKIP_LOGIN = '1'; $env:SB_LANG = 'en'; $env:SB_RENDER_MODE = 'gpu-next'; $env:SB_PLAY_FROM = 'Example'; $env:SB_PLAY_TYPE = 'movie'; $env:SB_PLAY_ID = 'tt1254207'; $env:SB_PLAY_VID = 'tt1254207'
    $p = Start-Process "$app\stremioorigin.exe" -PassThru -WorkingDirectory $app -RedirectStandardError "$root\out\hdr.log" -RedirectStandardOutput "$root\out\hdr.txt"; try { $p.PriorityClass = 'Idle'; $p.ProcessorAffinity = 7 } catch { }
    Start-Sleep 30; $p.Refresh(); $h = $p.MainWindowHandle; "hdr: after 30 s, ended $($p.HasExited)" | Out-File "$root\out\list-hdr.txt"; Screen "$root\out\hdr-0.png"; Send
    [K]::SetForegroundWindow($h) | Out-Null; [K]::Key($h, 0x0D, 0x1C, $false); foreach ($i in 1..3) { Start-Sleep 1; Screen "$root\out\hdr-$i.png" }; Send
    [K]::Key($h, 0x28, 0x50, $true); Start-Sleep 1; foreach ($i in 1..3) { [K]::Key($h, 0x27, 0x4D, $true); Start-Sleep -Milliseconds 400 }; [K]::Key($h, 0x0D, 0x1C, $false); foreach ($i in 4..6) { Start-Sleep 1; Screen "$root\out\hdr-$i.png" }; Send
    if (!$p.HasExited) { Stop-Process -Id $p.Id -Force }
  }
}
