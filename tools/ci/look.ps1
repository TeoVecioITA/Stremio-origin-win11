# the app opened on the runner (no account, a data folder of its own), its pages drawn to out\*.png
$ErrorActionPreference = 'Stop'
$root = (Get-Location).Path; $data = "$root\look-data"; $sl = $root -replace '\\', '/'
New-Item -ItemType Directory -Force $data | Out-Null
function Look($name, $frames, $vars) {
  if ($env:LOOK_ONLY -match "look: ([a-z0-9 ]+)" -and $name -notin "welcome", "home" -and $name.Split("-")[0] -notin $Matches[1].Trim().Split(" ")) { return } # "look: two hold" in the commit's words: those pages alone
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
foreach ($g in '0,2', '1,0', '1,1', '1,2', '1,3', '2,0', '3,1', '5,0', '6,0', '6,2') { Look "guide-$($g -replace ',', '-')" @(360) @{ SB_GUIDE = '1'; SB_GUIDE_AT = "$g,1.0" } } # the guide's pages, each held at its point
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
Look 'whos' @(260, 330) @{ SB_OPEN = 'whos'; SB_SCRIPT = '215:press 860 530,300:release 860 530' } # a face held with the mouse: its line, then its editor
Look 'faces' @(450, 500, 560, 660) @{ SB_OPEN = 'whos'; SB_SCRIPT = '215:press 860 530,300:release 860 530,350:ok,400:up,415:right,460:down,510:right,580:ok' } # the faces to choose from: the Objects tab, the 8 ball large, the dice, the dice taken (the profile keeps them: small in the clock from here on)
Look 'dev' @(420, 470, 640) @{ SB_SCRIPT = '380:dev,430:down,436:down,442:down,448:down,560:dev limitcard' } # the test panel over Home; one of its events
Look 'limitcard' @(400, 430, 460, 490) @{ SB_SCRIPT = '300:dev limitcard,475:left' } # the day's limit: its clock turning, then the red button in focus
foreach ($ev in 'support', 'crash', 'waitmsg', 'limitcard', 'saver', 'news', 'stats') { Look "devhome-$ev" @(360, 560) @{ SB_SCRIPT = "300:dev $ev" } } # each of the panel's events, on Home
Look 'search' @(700) @{ SB_OPEN = 'search:dune' }
Look 'settings' @(500, 800) @{ SB_OPEN = 'settings:'; SB_SCRIPT = '520:down,540:down,560:down,580:right' }
# Discord's page, its switch on (the rows under it) and off; the id is made up, and no Discord is here to hear it
Look 'discord-on' @(500) @{ SB_OPEN = 'settings:Discord:discordOn=true'; SB_DISCORD_ID = '100000000000000000' }
Look 'discord-off' @(500) @{ SB_OPEN = 'settings:Discord:discordOn=false'; SB_DISCORD_ID = '100000000000000000' }
# long names, whole everywhere: the page, the clock's glass with the quick switch under it, Settings' cards, the editor
$names = 'import json,os,sys; p,on=sys.argv[1:]; os.makedirs(os.path.dirname(p),exist_ok=True); d=json.load(open(p,encoding=~utf-8~)) if os.path.exists(p) else {}; was=d.pop(~profilesWas~,None); N=[(~main~,~Maria Grazia~),(~aaaaaaa1~,~Massimiliano~),(~aaaaaaa2~,~Leo~),(~aaaaaaa3~,~Mohammed Wilhelm~)]; new={~acct~:~~,~active~:~main~,~ctr~:9,~ask~:~false~,~list~:[{~id~:i,~name~:n,~face~:{~s~:k+4,~p~:k+12},~ord~:k,~r~:k+1,~by~:~look0000~} for k,(i,n) in enumerate(N)]}; d.update({~profilesWas~:d.get(~profiles~),~profiles~:new} if on==~1~ else ({~profiles~:was} if was else {})); on==~1~ or was or d.pop(~profiles~,None); json.dump(d,open(p,~w~,encoding=~utf-8~),ensure_ascii=False)'.Replace('~', "'")
if (!$env:LOOK_ONLY -or $env:LOOK_ONLY -notmatch 'look: ' -or $env:LOOK_ONLY -match 'look: [a-z0-9 ]*names') {
  $ns = "$data\StremioOrigin\state.json"; python -I -c $names $ns 1
  Look 'names' @(330) @{ SB_OPEN = 'whos' }
  Look 'names-bar' @(660, 760) @{ SB_SCRIPT = '600:up,608:right,616:right,624:right,632:right,680:ok' }
  Look 'names-set' @(500) @{ SB_OPEN = 'settings:Profiles' }
  Look 'names-edit' @(420) @{ SB_OPEN = 'whos'; SB_SCRIPT = '215:press 392 530,300:release 392 530' }
  # the TMDB key for some of them only (a made-up key, gone afterwards)
  $nk = 'import json,sys; p=sys.argv[1]; d=json.load(open(p,encoding=~utf-8~)); d.update({~tmdbAll~:~false~,~tmdbNot~:~aaaaaaa2~}) if sys.argv[2]==~1~ else [d.pop(k,None) for k in (~tmdbAll~,~tmdbNot~)]; json.dump(d,open(p,~w~,encoding=~utf-8~),ensure_ascii=False)'.Replace('~', "'")
  python -I -c $nk $ns 1; [IO.File]::WriteAllText("$data\StremioOrigin\tmdb.key", '0123456789abcdef0123456789abcdef')
  Look 'names-keys' @(500) @{ SB_OPEN = 'settings:Keys'; SB_SCRIPT = '330:down,350:down,370:down,390:down' }
  Remove-Item "$data\StremioOrigin\tmdb.key" -ErrorAction SilentlyContinue; python -I -c $nk $ns 0
  python -I -c $names $ns 0
}
pwsh tools/ci/films.ps1; $w = "$root\look-film"
if (Test-Path "$w\film.mkv") {
  $srv = Start-Process python -ArgumentList "-I", "$root\tools\ci\serve.py", $w, '8765' -PassThru -WindowStyle Hidden
  $film = @{ SB_PLAY = 'http://127.0.0.1:8765/film.mkv'; SB_PLAY_TITLE = 'Prova 1080p' }
  try {
    Look 'player' @(700, 900) ($film + @{ SB_SCRIPT = '640:down' })
    # two languages at once, the usual one styled by the file: under the controls, back down, beside an open menu
    $two = @{ SB_PLAY = 'http://127.0.0.1:8765/styled.mkv'; SB_PLAY_TITLE = 'Due lingue' }; $st = "$data\StremioOrigin\state.json"; $sub2 = 'import json,os,sys; p,v=sys.argv[1:]; os.makedirs(os.path.dirname(p),exist_ok=True); d=json.load(open(p,encoding="utf-8")) if os.path.exists(p) else {}; d["sub2Lang"]=v.strip("-"); d["subsLang"]="ita" if v.strip("-") else "eng"; json.dump(d,open(p,"w",encoding="utf-8"),ensure_ascii=False)'.Replace('"', "'")
    python -I -c $sub2 $st eng
    Look 'two' @(630, 650, 655, 660, 700, 1000) ($two + @{ SB_SCRIPT = '640:down' })
    Look 'devfilm' @(700, 800, 900, 1100) ($two + @{ SB_SCRIPT = '640:dev,740:dev sting,840:dev intro,960:dev credits' }) # over a film
    Look 'devfail' @(760) ($two + @{ SB_SCRIPT = '640:dev fail' })
    $ep = @{ SB_PLAY = $two.SB_PLAY; SB_PLAY_TYPE = 'series'; SB_PLAY_ID = 'tt0903747'; SB_PLAY_VID = 'tt0903747:1:3'; SB_PLAY_TITLE = 'Breaking Bad' } # an episode: the questions and the cards of a series
    foreach ($ev in 'still', 'recap', 'slow', 'limit') { Look "devserie-$ev" @(700, 860) ($ep + @{ SB_SCRIPT = "640:dev $ev" }) }
    Look 'delay' @(690, 760, 900) ($film + @{ SB_PLAY_TRAY = 'aud'; SB_SCRIPT = '640:right,650:right,660:right,670:ok,700:right,710:ok,713:ok,716:ok,719:ok,722:ok,725:ok' }) # the sound's delay
    Look 'twotray' @(900) ($two + @{ SB_PLAY_TRAY = 'subs' })
    python -I -c $sub2 $st -
    Look 'left' @(900) ($film + @{ SB_SCRIPT = '640:back,680:back,720:back' }) # out of the film: the page again
    Look 'said' @(900, 1000) ($film + @{ SB_SCRIPT = '860:chdown' })
    Look 'line' @(760, 900) ($film + @{ SB_SCRIPT = '700:chup,820:left,830:left' })
    Look 'menus' @(700, 800) ($film + @{ SB_SCRIPT = '600:down,610:right,620:right,630:right,640:ok,740:back,750:right,760:right,770:right,780:ok' })
    python -I "$root\tools\ci\addon.py" "$data\StremioOrigin\state.json" 8765 | Tee-Object -Append "$root\out\look.txt"
    # an episode played to its end with nobody there: the next one starts and waits under the question; Continue plays it
    $ask = 'import json,sys; p,v=sys.argv[1:]; d=json.load(open(p,encoding=~utf-8~)); d.pop(~stillAsk~,None); d.update({~stillAsk~:v} if v!=~-~ else {}); json.dump(d,open(p,~w~,encoding=~utf-8~),ensure_ascii=False)'.Replace('~', "'")
    python -I -c $ask $st 1; Look 'stillflow' @(700, 1500, 1700, 1830, 2000) ($ep + @{ SB_SCRIPT = '640:dev end,1800:ok' }); python -I -c $ask $st -
    if (Test-Path "$root\out\stillflow.log") { Select-String -Path "$root\out\stillflow.log" -Pattern '\[still\]|\[player\]|\[lib\]' | % { $_.Line.Substring(0, [Math]::Min(160, $_.Line.Length)) } | Tee-Object -Append "$root\out\look.txt" } # (not when only other pictures were asked for)
    Look 'sources' @(600, 700, 800, 900) @{ SB_OPEN = 'streams:movie:tt1375666:Inception'; SB_SCRIPT = '620:up,640:ok,720:right,740:right,760:ok,820:right,840:ok' }
    Look 'waitgo' @(380, 480, 640, 750, 900) @{ SB_SCRIPT = '300:dev waitmsg,400:ok,700:back,760:back' } # a film waited for: Watch now, then out of it: its own page
    Look 'waitlater' @(440, 560) @{ SB_SCRIPT = '300:dev waitmsg,400:right,480:ok' } # and Later: the page as it was
    Look 'heart' @(350, 366, 374, 382, 390, 398, 410) @{ SB_SCRIPT = '300:marks,360:ok' } # the marks at a film's end: the heart filling
    Look 'thumbup' @(366, 372, 380, 392) @{ SB_SCRIPT = '300:marks,340:right,360:ok' }
    Look 'thumbdown' @(366, 372, 380, 392) @{ SB_SCRIPT = '300:marks,330:right,345:right,360:ok' }
    Look 'warn' @(560, 760) @{ SB_SCRIPT = '500:say No films found for this person,700:say Addons updated' } # a notice of what went wrong, and a plain one
    Look 'hold' @(740, 840) @{ SB_OPEN = 'streams:movie:tt1375666:Inception'; SB_SCRIPT = '700:press 1500 620,800:release 1500 620' } # a source held with the mouse: its details
    Look 'folders' @(700, 1000) @{ SB_OPEN = 'disc' }
  } finally { Stop-Process -Id $srv.Id -Force }
} else { 'no ffmpeg: no film' | Tee-Object -Append "$root\out\look.txt" }
