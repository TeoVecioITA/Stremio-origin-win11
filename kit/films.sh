set -e; mkdir -p f; cd f
curl -fsSL --retry 3 -o b.zip https://download.blender.org/demo/movies/BBB/bbb_sunflower_1080p_30fps_normal.mp4.zip; unzip -q b.zip; mv *.mp4 bbb.mp4
python3 - <<'P'
en = ["Good morning, little rabbit.", "The sun is already up.", "Who is hiding behind the tree?", "Nobody. It must be the wind.", "Look at that butterfly!", "Give me back that apple.", "You will be sorry for this.", "I have a plan."]
it = ["Buongiorno, coniglietto.", "Il sole è già alto.", "Chi si nasconde dietro l'albero?", "Nessuno. Sarà il vento.", "Guarda che farfalla!", "Ridammi quella mela.", "Te ne pentirai.", "Ho un piano."]
t = lambda s: f"{int(s//3600):02}:{int(s%3600//60):02}:{int(s%60):02},{int(s*1000%1000):03}"
for n, l in (("en", en), ("it", it)):
    open(n + ".srt", "w", encoding="utf-8").write("".join(f"{i+1}\n{t(i*4)} --> {t(i*4+3.8)}\n{l[i%8]}\n\n" for i in range(150)))
P
ffmpeg -v error -y -i bbb.mp4 -i en.srt -i it.srt -map 0:v:0 -map 0:a:0 -map 0:a:0 -map 1 -map 2 -vf scale=1280:720,fps=24 -c:v libx264 -preset veryfast -crf 21 -g 48 -c:a aac -ac 2 -b:a 96k -c:s srt -metadata:s:a:0 language=eng -metadata:s:a:1 language=ita -metadata:s:s:0 language=eng -metadata:s:s:1 language=ita film.mkv
printf '1\n00:03:10,000 --> 00:03:12,000\nGood night.\n' > late.srt # no line while the list is open
M=(); I=(); k=0; for l in eng ita spa fre ger por dut pol swe nor dan fin cze hun rum gre tur heb ara hin jpn kor chi vie ukr rus; do M+=(-map 1); I+=(-metadata:s:s:$k language=$l); k=$((k+1)); done
ffmpeg -v error -y -i film.mkv -i late.srt -map 0:v -map 0:a:0 "${M[@]}" -t 200 -c copy "${I[@]}" many.mkv
python3 - <<'P' # lines with a style of their own, and a sign at the top
en = ["Good morning, little rabbit.", "The sun is already up.", "Who is hiding behind the tree?", "Nobody. It must be the wind.", "Look at that butterfly!", "Give me back that apple.", "You will be sorry for this.", "I have a plan."]
t = lambda s: f"{int(s//3600)}:{int(s%3600//60):02}:{s%60:05.2f}"; L = [f"Dialogue: 0,{t(0)},{t(600)},Sign,,0,0,0,,A sign of the film"]
L += [f"Dialogue: 0,{t(i*4)},{t(i*4+3.8)},Line,,0,0,0,,{en[i%8]}" for i in range(150)]
F = "Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding"
open("s.ass", "w", encoding="utf-8").write("[Script Info]\nScriptType: v4.00+\nPlayResX: 1920\nPlayResY: 1080\n\n[V4+ Styles]\nFormat: " + F + "\nStyle: Line,Arial,72,&H0000E6FF,&H0,&H00301000,&H80000000,-1,-1,0,0,100,100,0,0,1,5,2,2,60,60,50,1\nStyle: Sign,Arial,48,&H00FFFFFF,&H0,&H00803000,&H0,-1,0,0,0,100,100,0,0,1,4,0,8,60,60,50,1\n\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n" + "\n".join(L) + "\n")
P
ffmpeg -v error -y -i film.mkv -i s.ass -map 0:v -map 0:a:0 -map 1 -c copy -metadata:s:s:0 language=eng -disposition:s:0 default styled.mkv
{ ffmpeg -v error -y -t 330 -i film.mkv -i en.srt -map 0:v:0 -map 0:a:0 -map 1 -vf "scale=960:540,format=yuv420p,setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709:range=tv,zscale=t=linear:npl=200,format=gbrpf32le,zscale=p=bt2020,zscale=t=smpte2084:m=bt2020nc:r=tv,format=yuv420p10le" -c:v libx265 -preset veryfast -crf 22 -x265-params "log-level=error:hdr10=1:repeat-headers=1:colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc:master-display=G(13250,34500)B(7500,3000)R(34000,16000)WP(15635,16450)L(10000000,50):max-cll=400,200" -c:a copy -c:s srt -metadata:s:s:0 language=eng hdr.mkv; } > hdr.txt 2>&1 || { ffmpeg -hide_banner -filters 2>/dev/null | grep -i scale; ffmpeg -hide_banner -v error -y -t 330 -i film.mkv -i en.srt -map 0:v:0 -map 0:a:0 -map 1 -vf scale=960:540:out_color_matrix=bt2020,format=yuv420p10le -c:v libx265 -preset veryfast -crf 22 -x265-params log-level=error:hdr10=1:repeat-headers=1:colorprim=bt2020:transfer=smpte2084:colormatrix=bt2020nc:max-cll=400,200 -c:a copy -c:s srt hdr.mkv; } >> hdr.txt 2>&1 || true
ls -l >> hdr.txt; rm b.zip bbb.mp4 *.srt s.ass; ls -l
