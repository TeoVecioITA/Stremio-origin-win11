$F = 'http://127.0.0.1:8765/film.mkv'; $movie = @{ SB_PLAY = $F; SB_PLAY_TYPE = 'movie'; SB_PLAY_ID = 'tt1254207'; SB_PLAY_VID = 'tt1254207'; SB_PLAY_TITLE = 'Big Buck Bunny' }
$ep = @{ SB_PLAY = $F; SB_PLAY_TYPE = 'series'; SB_PLAY_ID = 'tt0903747'; SB_PLAY_VID = 'tt0903747:1:3'; SB_PLAY_TITLE = 'Breaking Bad' }
$epAddon = @{ SB_PLAY_FROM = 'Example'; SB_PLAY_TYPE = 'series'; SB_PLAY_ID = 'tt0903747'; SB_PLAY_VID = 'tt0903747:1:3' }; $tv = @{ SB_NO_TEXTINPUT = '1' }
switch ($group) {
  'film' {
    Shot '36-tracks' @(700, 860) (@{ SB_PLAY = 'http://127.0.0.1:8765/many.mkv'; SB_PLAY_TYPE = 'movie'; SB_PLAY_ID = 'tt1254207'; SB_PLAY_VID = 'tt1254207'; SB_PLAY_TITLE = 'Big Buck Bunny'; SB_PLAY_TRAY = 'subs'; SB_SCRIPT = ((0..9 | % { "$(720 + 8 * $_):down" }) -join ',') }) @{}
    Shot '54-find' @(740, 960, 1060) ($movie + $tv + @{ SB_PLAY_BTN = 'find'; SB_SCRIPT = '640:down,670:ok,760:ok,765:down,770:right,775:right,780:right,785:right,790:right,795:ok,800:ok,805:left,810:left,815:left,820:left,825:ok,830:up,835:right,840:right,845:right,850:ok' }) @{}
    Shot '60-said' @(730, 760, 800) ($movie + @{ SB_SCRIPT = '690:chdown' }) @{ subsLang = '' }
  }
  'series' {
    Shot '41-slow' @(1000, 1300) ($epAddon + @{ SB_SCRIPT = '680:dev slow' }) @{}
    Shot '42-next' @(1000, 1150, 1300) ($epAddon + @{ SB_SCRIPT = '640:dev nextcard' }) @{}
    Shot '61-recap' @(720) ($ep + @{ SB_SCRIPT = '640:dev recap' }) @{}
    Shot '44-filler' @(560, 660, 760, 860) @{ SB_OPEN = 'detail:series:tt0409591'; SB_SCRIPT = '500:down,600:down,700:right,710:right,720:right,800:down' } @{}
    Shot '64-series' @(540, 600, 660, 720, 780, 840) @{ SB_OPEN = 'detail:series:tt0903747'; SB_SCRIPT = '500:right,560:right,620:right,680:right,740:right,800:right' } @{}
    Shot '67-again' @(500, 600, 660, 720, 780, 840) @{ SB_OPEN = 'detail:series:tt7366338'; SB_SCRIPT = '560:right,620:right,680:right,740:right,800:right' } @{}
    Shot '51-limit' @(660) @{ SB_SCRIPT = '500:dev limitcard' } @{}
  }
  'pages' {
    Shot '52-cats' @(700, 800) @{ SB_OPEN = 'cats'; SB_SCRIPT = '600:up,620:up,640:right,660:ok' } @{}
    Shot '53-calendar' @(700, 1000) @{ SB_OPEN = 'cal' } @{}
    Shot '55-folders' @(800, 1000) @{ SB_OPEN = 'disc'; SB_SCRIPT = '850:down,870:down' } @{}
    Shot '63-pick' @(700, 900, 1100) @{ SB_OPEN = 'disc'; SB_SCRIPT = '600:up,620:left,640:ok,740:ok,920:down,940:down,960:down,980:ok' } @{}
    Shot '66-recent' @(600) ($tv + @{ SB_OPEN = 'search:' }) @{}
    Shot '69-tell' @(600, 760, 840) @{ SB_OPEN = 'cats'; SB_SCRIPT = '620:down,640:down,660:okdown,740:okup' } @{ watchFor = $null }
  }
  'home' {
    Shot '58-top' @(520) @{} @{ topBar = 'both' }
    Shot '58-icons' @(520) @{} @{ topBar = 'icons' }
    Shot '57-since' @(580, 660, 740, 820, 900, 980, 1060, 1140, 1220, 1300) @{ SB_SCRIPT = '400:dev since,600:down,680:down,760:down,840:down,920:down,1000:down,1080:down,1160:down,1240:down' } @{}
    Shot '48-whos' @(200, 300, 460) @{ SB_OPEN = 'whos'; SB_SCRIPT = '215:press 960 530,300:release 960 530,360:down,370:down,380:down' } @{}
    Shot '71-phone' @(420) ($tv + @{ SB_OPEN = 'whos'; SB_SCRIPT = '215:press 1244 530,222:release 1244 530' }) @{}
    Shot '46-trailers' @(500) @{ SB_OPEN = 'settings:Trailers' } @{}
    Shot '49-year' @(500, 700, 1000) @{ SB_OPEN = 'settings:Profiles'; SB_SCRIPT = '520:down,540:down,560:ok' } @{}
    Shot '50-copy' @(560, 760) @{ SB_OPEN = 'settings:Profiles'; SB_SCRIPT = '520:down,530:down,540:down,580:ok' } @{}
    Shot '65-hide' @(620, 660, 720) @{ SB_OPEN = 'settings:Playback'; SB_SCRIPT = '500:down,506:down,512:down,518:down,524:down,530:down,536:down,542:down,548:down,554:down,560:down,566:down,572:down,578:down,584:down,590:down,596:down,602:down,608:down,614:down,620:down,626:down,632:down,638:down,644:down,650:down,656:down,662:down,668:down,674:down,680:down,686:down' } @{}
  }
}
