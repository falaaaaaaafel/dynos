# Where the time of an export goes that is not encoding (temporary).
cd /dynos/tests/render; mkdir -p /tmp/t
python3 -c 'import films, sys; films.make("motion", "/tmp/t/motion13.mp4", seconds=13, rate=30); films.make("grain", "/tmp/t/grain6.mp4", seconds=6, rate=30); films.make("grain", "/tmp/t/grain24.mp4", seconds=24, rate=60)'
ffmpeg -v error -i /tmp/t/grain24.mp4 -t 12 -vf scale=3840:2160 -r 30 -c:v libx264 -preset ultrafast -crf 18 -g 60 -c:a copy /tmp/t/large12.mp4
for f in motion13 grain6 grain24 large12; do
    a=$(date +%s.%N); ffmpeg -nostdin -v error -y -i /tmp/t/$f.mp4 -c:v libx264 -crf 19 -c:a aac /tmp/t/o.mp4; b=$(date +%s.%N)
    echo "== $f: ordinary $(bc <<< "$b - $a") s"; DYNOS_RENDER_TRACE=1 dynos-render --front --encode --replace /tmp/t/$f.mp4 /tmp/t/d.mp4; c=$(date +%s.%N); echo "== $f: dynos-render $(bc <<< "$c - $b") s"
done
ffmpeg -v error -y -i /tmp/t/motion13.mp4 -frames:v 60 -c:v ffv1 /tmp/t/a.mkv; for n in 1 2 3; do a=$(date +%s.%N); ffmpeg -v error -i /tmp/t/a.mkv -i /tmp/t/a.mkv -lavfi "libvmaf=n_threads=4:n_subsample=$n:feature=name=psnr" -f null -; b=$(date +%s.%N); echo "== VMAF of 60 pictures, one in $n: $(bc <<< "$b - $a") s"; done
