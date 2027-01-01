$root = (Get-Location).Path; New-Item -ItemType Directory -Force "$root\out" | Out-Null
# a film of our own (a test card, two sounds, two languages of subtitles), from a server that answers in parts as the real ones
$ff = (Get-Command ffmpeg -ErrorAction SilentlyContinue).Source; if (!$ff) { $ff = 'C:\msys64\ucrt64\bin\ffmpeg.exe' }
if (!(Test-Path $ff)) { 'no ffmpeg: no film'; exit 0 }
$w = "$root\look-film"; New-Item -ItemType Directory -Force $w | Out-Null
foreach ($l in 'it', 'en') { $s = ''; for ($i = 0; $i -lt 100; $i++) { $a = [TimeSpan]::FromSeconds($i * 3); $b = $a.Add([TimeSpan]::FromSeconds(2.8)); $s += "$($i + 1)`n$($a.ToString('hh\:mm\:ss')),000 --> $($b.ToString('hh\:mm\:ss')),800`n$(if ($l -eq 'it') { "Battuta numero $i" } else { "Line number $i" })`n`n" }; [IO.File]::WriteAllText("$w\$l.srt", $s) }
& $ff -v error -y -f lavfi -i "testsrc2=s=1280x720:r=24:d=300" -f lavfi -i "sine=440:d=300,volume=0.05" -f lavfi -i "sine=660:d=300,volume=0.05" -i "$w\it.srt" -i "$w\en.srt" -map 0 -map 1 -map 2 -map 3 -map 4 -c:v libx264 -preset ultrafast -crf 30 -g 48 -c:a aac -c:s srt -metadata:s:a:0 language=ita -metadata:s:a:1 language=eng -metadata:s:s:0 language=ita -metadata:s:s:1 language=eng "$w\film.mkv"
# the same with Italian lines styled by the file (big, at its own place; a sign in the corner), and English ones to go with them
$s = "[Script Info]`nScriptType: v4.00+`nPlayResX: 1920`nPlayResY: 1080`n`n[V4+ Styles]`nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding`nStyle: Default,Trebuchet MS,75,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,3.5,1,2,100,100,40,1`n`n[Events]`nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text`n"
$s += "Dialogue: 0,0:00:00.00,0:04:59.00,Default,,0,0,0,,{\pos(300,300)}CARTELLO`n"; for ($i = 0; $i -lt 30; $i++) { $a = [TimeSpan]::FromSeconds($i * 10); $b = $a.Add([TimeSpan]::FromSeconds(9.8)); $s += "Dialogue: 0,$($a.ToString('h\:mm\:ss\.ff')),$($b.ToString('h\:mm\:ss\.ff')),Default,,0,0,0,,Senti, gia che ci sei,\Nho un altro lavoro per te $i.`n" }
[IO.File]::WriteAllText("$w\styled.ass", $s)
& $ff -v error -y -i "$w\film.mkv" -i "$w\styled.ass" -map 0:v -map 0:a:0 -map 1 -map 0:s:1 -c copy -metadata:s:s:0 language=ita -metadata:s:s:1 language=eng "$w\styled.mkv"
# the whole film, small, to take home: for what wants jumps and time
& $ff -v error -y -i "$w\film.mkv" -map 0 -vf scale=640:360 -c:v libx264 -preset veryfast -crf 34 -g 48 -c:a copy -c:s copy "$root\out\lungo.mkv"
# two short ones to take home (the same card, its sound low): plain, and HDR10
& $ff -v error -y -t 60 -i "$w\film.mkv" -map 0 -c copy "$root\out\prova.mkv"
& $ff -v error -y -f lavfi -i "testsrc2=s=1920x1080:r=24:d=30" -f lavfi -i "sine=440:d=30" -af "volume=0.05" -pix_fmt yuv420p10le -c:v libx265 -preset ultrafast -crf 32 -x265-params "log-level=error:hdr10=1:repeat-headers=1:colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc:master-display=G(13250,34500)B(7500,3000)R(34000,16000)WP(15635,16450)L(10000000,50):max-cll=1000,400" -color_primaries bt2020 -color_trc smpte2084 -colorspace bt2020nc -c:a aac "$root\out\prova-hdr10.mkv"
