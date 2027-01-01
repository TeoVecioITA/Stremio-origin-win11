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
rm b.zip bbb.mp4 *.srt; ls -l
