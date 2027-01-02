$F = 'http://127.0.0.1:8765/film.mkv'; $movie = @{ SB_PLAY = $F; SB_PLAY_TYPE = 'movie'; SB_PLAY_ID = 'tt1254207'; SB_PLAY_VID = 'tt1254207'; SB_PLAY_TITLE = 'Big Buck Bunny' }
$ep = @{ SB_PLAY = $F; SB_PLAY_TYPE = 'series'; SB_PLAY_ID = 'tt0903747'; SB_PLAY_VID = 'tt0903747:1:3'; SB_PLAY_TITLE = 'Breaking Bad' }
$epAddon = @{ SB_PLAY_FROM = 'Example'; SB_PLAY_TYPE = 'series'; SB_PLAY_ID = 'tt0903747'; SB_PLAY_VID = 'tt0903747:1:3' }; $tv = @{ SB_NO_TEXTINPUT = '1' }
$sty = $movie.Clone(); $sty.SB_PLAY = 'http://127.0.0.1:8765/styled.mkv'
switch ($group) {
  'limit' { Shot '51-limit' @(560, 620) @{ SB_SCRIPT = '400:dev limitcard' } @{} }
  'two' {
    Shot '38-second' @(700, 760, 820) ($movie + @{ SB_PLAY_TRAY='subs'; SB_SCRIPT='640:right,790:back,795:back' }) @{ sub2Lang='ita' }
    Shot '38-plain' @(700, 800, 860, 920) ($movie + @{ SB_SCRIPT='880:ok' }) @{ sub2Lang='ita' }
    Shot '69-card' @(460, 520) @{ SB_SCRIPT = '400:dev waitmsg' } @{ bgTrailer = 'false' }
  }
  'before' { Shot '72-before' @(690, 800, 860) ($sty + @{ SB_SCRIPT = '720:ok' }) @{} }
  'after' {
    Shot '72-after' @(690, 800, 860) ($sty + @{ SB_SCRIPT = '720:ok' }) @{}
    Shot '72-face' @(235, 250, 265, 340) @{ SB_OPEN = 'whos'; SB_SCRIPT = '215:press 960 530,300:release 960 530' } @{}
    Shot '72-source' @(625, 640, 655, 760) @{ SB_OPEN = 'streams:movie:tt1254207:Big Buck Bunny'; SB_SCRIPT = '600:press 1400 660,700:release 1400 660' } @{}
  }
  'film' {
    Add-Content "$env:windir\System32\drivers\etc\hosts" "`n127.0.0.1 opensubtitles-v3.strem.io" # only the film's own made-up lines
    Shot '54-find' @(900, 1060) ($movie + $tv + @{ SB_PLAY_BTN = 'find'; SB_SCRIPT = '640:down,670:ok,760:ok,765:down,770:right,775:right,780:right,785:right,790:right,795:ok,800:ok,805:left,810:left,815:left,820:left,825:ok,830:up,835:right,840:right,845:right,850:ok' }) @{}
  }
  'series' {
    Shot '41-slow' @(1100, 1500) ($epAddon + @{ SB_SCRIPT = '680:dev slow' }) @{ recapAfter = 'off' }
    Shot '42-next' @(900, 940, 970) ($epAddon + @{ SB_SCRIPT = '640:dev nextcard' }) @{ recapAfter = 'off'; subsLang = '' }
    Shot '67-again' @(960) @{ SB_OPEN = 'detail:series:tt7366338'; SB_SCRIPT = '560:right,600:right,640:right,680:right,720:right,760:right,800:right' } @{}
  }
  'pages' {
    Shot '52-cats' @(760, 900) @{ SB_OPEN = 'cats'; SB_SCRIPT = '620:down,660:right,700:ok' } @{}
    Shot '52-genres' @(900) @{ SB_OPEN = 'cats'; SB_SCRIPT = '620:down,650:right,680:right,710:ok' } @{}
    Shot '63-pick' @(1300, 1600) @{ SB_OPEN = 'disc'; SB_SCRIPT = '600:up,620:left,640:ok,740:ok,800:down,830:down,860:down,890:down,920:ok,950:ok' } @{}
  }
  'home' {
    Shot '46-home' @(620, 760, 900) @{} @{}
    Shot '58-top' @(560) @{} @{ topBar = 'both'; bgTrailer = 'false' }
    Shot '58-icons' @(560) @{} @{ topBar = 'icons'; bgTrailer = 'false' }
    Shot '57-since' @(730, 870, 1010, 1150, 1290) @{ SB_SCRIPT = '400:dev since,600:down,740:down,880:down,1020:down,1160:down' } @{ bgTrailer = 'false' }
    Shot '71-phone' @(460) ($tv + @{ SB_OPEN = 'whos'; SB_SCRIPT = '215:press 1244 530,222:release 1244 530,300:down,304:right,308:right,312:ok,320:up,324:right,328:right,332:right,336:right,340:right,344:right,350:ok,360:left,362:left,364:left,366:left,368:left,370:left,372:left,374:left,380:ok,400:move 1900 20' }) @{}
    Shot '65-hide' @(740, 860, 980, 1100, 1220, 1340) @{ SB_OPEN = 'settings:Playback'; SB_SCRIPT = ((0..29 | % { "$(500 + 30 * $_):down" }) -join ',') } @{}
  }
  'tvfour' {
    $ppl = @{ profiles = @{ acct = '5f000000'; active = 'main'; ask = 'false'; ctr = 9; list = @(@{ id = 'main'; name = 'Maria Grazia'; face = @{ s = 4; p = 12 }; ord = 0; r = 1; by = 'shots000' }, @{ id = 'aaaaaaa1'; name = 'Maximilian'; face = @{ s = 5; p = 13 }; ord = 1; r = 2; by = 'shots000' }, @{ id = 'aaaaaaa2'; name = 'Leo'; face = @{ s = 6; p = 14 }; ord = 2; r = 3; by = 'shots000' }, @{ id = 'aaaaaaa3'; name = 'Christopher John'; face = @{ s = 7; p = 15 }; ord = 3; r = 4; by = 'shots000' }) } }
    Shot 'n-page' @(330) @{ SB_OPEN = 'whos' } $ppl
    Shot 'n-bar' @(640, 720, 800) @{ SB_SCRIPT = '560:up,570:right,580:right,590:right,600:right,680:ok' } $ppl
    Shot 'n-set' @(500) @{ SB_OPEN = 'settings:Profiles' } $ppl
    Shot 'o-grid' @(300, 400, 470, 560, 640) @{ SB_OPEN = 'whos'; SB_SCRIPT = '200:hold,330:ok,410:right,418:right,426:right,434:up,442:up,500:right,508:down,580:ok' } @{}
    Shot 's-prof' @(500, 620) @{ SB_OPEN = 'settings:Profiles'; SB_SCRIPT = '520:right,540:down,555:down,570:down' } @{}
    [IO.File]::WriteAllText("$data\StremioOrigin\tmdb.key", '0123456789abcdef0123456789abcdef')
    Shot 't-keys' @(500, 600) @{ SB_OPEN = 'settings:Keys'; SB_SCRIPT = '330:down,350:down,370:down,390:down,520:down' } ($ppl + @{ tmdbAll = 'false'; tmdbNot = 'aaaaaaa2' })
    Shot 't-all' @(500) @{ SB_OPEN = 'settings:Keys'; SB_SCRIPT = '330:down,350:down' } $ppl
  }
}
