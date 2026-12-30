# Where the time of an export goes that is not encoding (temporary).
cd /dynos/tests/render; mkdir -p /tmp/t
python3 - <<'P'
import films
films.make("motion", "/tmp/t/motion13.mp4", seconds=13, rate=30); films.make("grain", "/tmp/t/grain6.mp4", seconds=6, rate=30)
films.make("grain", "/tmp/t/grain24.mp4", seconds=24, rate=60); films.make("grain", "/tmp/t/large12.mp4", size="3840x2160", rate=30, seconds=12); films.real("/tmp/t/real24.mp4", 8)
P
for f in motion13 grain6 grain24 real24 large12; do
    a=$(date +%s.%N); ffmpeg -nostdin -v error -y -i /tmp/t/$f.mp4 -c:v libx264 -crf 19 -c:a aac /tmp/t/o.mp4; b=$(date +%s.%N)
    echo "== $f: ordinary $(bc <<< "$b - $a") s"; DYNOS_RENDER_TRACE=1 dynos-render --front --encode --replace /tmp/t/$f.mp4 /tmp/t/d.mp4; c=$(date +%s.%N); echo "== $f: dynos-render $(bc <<< "$c - $b") s"
done
