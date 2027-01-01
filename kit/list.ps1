$F = 'http://127.0.0.1:8765/film.mkv'; $movie = @{ SB_PLAY = $F; SB_PLAY_TYPE = 'movie'; SB_PLAY_ID = 'tt1254207'; SB_PLAY_VID = 'tt1254207'; SB_PLAY_TITLE = 'Big Buck Bunny' }
$ep = @{ SB_PLAY = $F; SB_PLAY_TYPE = 'series'; SB_PLAY_ID = 'tt0903747'; SB_PLAY_VID = 'tt0903747:1:3'; SB_PLAY_TITLE = 'Breaking Bad' }
$epAddon = @{ SB_PLAY_FROM = 'Example'; SB_PLAY_TYPE = 'series'; SB_PLAY_ID = 'tt0903747'; SB_PLAY_VID = 'tt0903747:1:3' }
switch ($group) {
  'film' {
    Shot '36-tracks' @(700, 760) (@{ SB_PLAY = 'http://127.0.0.1:8765/many.mkv'; SB_PLAY_TYPE = 'movie'; SB_PLAY_ID = 'tt1254207'; SB_PLAY_VID = 'tt1254207'; SB_PLAY_TITLE = 'Big Buck Bunny'; SB_PLAY_TRAY = 'subs' }) @{}
    Shot '38-second' @(700, 760, 820) ($movie + @{ SB_PLAY_TRAY = 'subs'; SB_SCRIPT = '640:right,790:back,795:back' }) @{ sub2Lang = 'ita' }
    Shot '39-delay' @(690, 740) ($movie + @{ SB_PLAY_TRAY = 'aud'; SB_SCRIPT = '640:right,650:right,660:right,670:ok,690:right,700:ok,703:ok,706:ok' }) @{}
    Shot '45-sting' @(700) ($movie + @{ SB_SCRIPT = '640:dev sting' }) @{}
    Shot '54-find' @(720, 800, 880) ($movie + @{ SB_PLAY_BTN = 'find'; SB_SCRIPT = '640:down,670:ok,740:ok,760:right,780:ok,820:down,840:ok' }) @{}
    Shot '56-line' @(740, 800) ($movie + @{ SB_SCRIPT = '680:chup,760:left' }) @{}
    Shot '60-said' @(740, 800) ($movie + @{ SB_SCRIPT = '700:chdown' }) @{}
  }
  'series' {
    Shot '40-still' @(720) ($ep + @{ SB_SCRIPT = '640:dev still' }) @{}
    Shot '41-slow' @(760) ($epAddon + @{ SB_SCRIPT = '680:dev slow' }) @{}
    Shot '42-next' @(760, 900) ($epAddon + @{ SB_SCRIPT = '640:dev nextcard' }) @{}
    Shot '61-recap' @(720) ($ep + @{ SB_SCRIPT = '640:dev recap' }) @{}
    Shot '62-cast' @(760, 820) ($ep + @{ SB_PLAY_BTN = 'cast'; SB_SCRIPT = '640:down,670:ok' }) @{}
    Shot '44-filler' @(600, 800) @{ SB_OPEN = 'detail:series:tt0409591'; SB_SCRIPT = '500:down,540:down' } @{}
    Shot '64-series' @(600, 760) @{ SB_OPEN = 'detail:series:tt0903747'; SB_SCRIPT = '520:right,540:right,560:right,580:right' } @{}
    Shot '51-limit' @(560) @{ SB_SCRIPT = '400:dev limitcard' } @{}
  }
  'pages' {
    Shot '52-cats' @(700, 800) @{ SB_OPEN = 'cats'; SB_SCRIPT = '600:up,620:up,640:right,660:ok' } @{}
    Shot '53-calendar' @(700, 1000) @{ SB_OPEN = 'cal' } @{}
    Shot '55-folders' @(800, 1000) @{ SB_OPEN = 'disc'; SB_SCRIPT = '850:down,870:down' } @{}
    Shot '59-tiles' @(800, 830, 860) @{ SB_OPEN = 'disc'; SB_SCRIPT = '780:right' } @{ platTiles = 'anim' }
    Shot '63-pick' @(700, 900) @{ SB_OPEN = 'disc'; SB_SCRIPT = '600:up,620:left,640:ok,760:down,770:down,780:down,790:down,800:ok' } @{}
    Shot '66-recent' @(600) @{ SB_OPEN = 'search:' } @{}
    Shot '68-lists' @(520, 620) @{ SB_OPEN = 'menu:movie:tt1375666:Inception'; SB_SCRIPT = '440:down,460:down,540:ok' } @{}
    Shot '69-tell' @(560) @{ SB_OPEN = "menu:movie:$($ids.new):$($ids.newname)" } @{}
    Shot '70-night' @(600, 700) @{ SB_OPEN = 'night:tt1375666:Inception,tt0816692:Interstellar,tt1160419:Dune' } @{}
    Shot '43-sources' @(640, 760) @{ SB_OPEN = 'streams:movie:tt1254207:Big Buck Bunny'; SB_SCRIPT = '600:up' } @{}
  }
  'home' {
    Shot '46-home' @(420, 520, 700) @{} @{}
    Shot '58-top' @(420) @{} @{ topBar = 'both' }
    Shot '57-since' @(600, 700, 800) @{ SB_SCRIPT = '300:dev since,620:down,720:down' } @{}
    Shot '68-rows' @(700, 800) @{ SB_SCRIPT = '500:down,540:down,580:down,720:down' } @{}
    Shot '48-whos' @(300, 420) @{ SB_OPEN = 'whos'; SB_SCRIPT = '215:press 1000 530,300:release 1000 530,360:down,370:down,380:down' } @{}
    Shot '47-language' @(500) @{ SB_OPEN = 'settings:Language' } @{}
    Shot '46-trailers' @(500) @{ SB_OPEN = 'settings:Trailers' } @{}
    Shot '50-profiles' @(500, 640) @{ SB_OPEN = 'settings:Profiles'; SB_SCRIPT = '520:down,530:down,540:ok' } @{}
    Shot '65-playback' @(500, 700) @{ SB_OPEN = 'settings:Playback'; SB_SCRIPT = ((0..18 | % { "$(510 + 8 * $_):down" }) -join ',') } @{}
    Shot '49-about' @(500) @{ SB_OPEN = 'settings:About' } @{}
    Shot '39-audio' @(500) @{ SB_OPEN = 'settings:Audio and subtitles' } @{}
  }
}
