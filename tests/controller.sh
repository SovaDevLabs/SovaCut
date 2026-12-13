#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu

fixtures() {
    # Generate only synthetic clips. This step uses a full desktop FFmpeg.
    mkdir -p "$1"
    cd "$1"
    ff() { ffmpeg -y -v error -nostdin "$@"; }
    color() {
        size=$1 rate=$2 duration=$3
        shift 3
        ff -f lavfi -i "color=c=red:size=$size:rate=$rate:duration=$duration" -c:v libx264 "$@"
    }
    # Timestamp with hundredths of a second and simultaneous flash/tone at t=10.
    ff -f lavfi -i 'testsrc=s=320x180:r=30:d=22:n=2' \
        -f lavfi -i 'aevalsrc=0.3*sin(2*PI*880*t)*between(t\,10\,10.1):s=48000:d=22' \
        -vf "drawbox=c=white:t=fill:enable='between(n,300,302)'" \
        -ac 2 -c:a aac -c:v libx264 -pix_fmt yuv420p -preset ultrafast base.mp4
    ff -display_rotation 90 -i base.mp4 -c copy -metadata comment=private \
        -metadata location=+55.000+037.000/ "Тест ролика.mp4"
    ff -i base.mp4 -t 2 -c copy quicktime.mov
    ff -i base.mp4 -t 2 -c copy matroska.mkv
    ff -i base.mp4 -t 2 -c:v copy -ac 6 -c:a aac surround.mp4
    color 96x96 24 0.5 short.mp4
    color 96x96 24 1 silent.mp4
    color 96x96 30 1.033333 odd.mp4
    color 96x96 1 601 long.mp4
    color 96x96 2 300 budget.mp4
    color 96x96 120 2 fast.mp4
    color 96x96 24 2 -x264-params transfer=smpte2084 hdr.mp4
    color 96x96 24 2 -pix_fmt yuv420p10le deep.mp4
    color 96x96 24 2 -c:v libx265 -x265-params 'log-level=error:pools=1' hevc.mp4
    color 1200x1200 1 2 square.mp4
    color 1600x900 1 2 fit.mp4
    color 960x540 1 100 low.mp4
    color 192x108 60 2 sixty.mp4
    printf 'not a video' > damaged.mp4
}

run() {
    dir=$(cd "$1" && pwd)
    testbin=$2
    codecs=$(cd "$3" && pwd)
    scratch=$(mktemp -d)
    trap 'rm -rf "$scratch"' EXIT
    cp "$testbin" "$scratch/controller-test"
    ln -s "$codecs/ffprobe" "$scratch/ffprobe"
    # Fault injection is isolated in the temporary test directory.
    cat > "$scratch/ffmpeg" <<'WRAPPER'
#!/bin/sh
set -eu
for last do :; done
case "$last" in
    *.part) ;;
    *) exec "$REAL_FFMPEG" "$@" ;;
esac
case "${FAULT:-}" in
    write) echo 'No space left on device' >&2; exit 1 ;;
    crash) kill -KILL $$ ;;
    cancel) trap '' TERM; echo 'partial' > "$last"; exec sleep 15 ;;
    retry|oversize)
        if test "$FAULT" = oversize || ! test -e "$RETRIED"; then
            touch "$RETRIED"
            truncate -s 10000001 "$last"
            exit 0
        fi ;;
esac
exec "$REAL_FFMPEG" "$@"
WRAPPER
    chmod +x "$scratch/ffmpeg"
    export REAL_FFMPEG="$codecs/ffmpeg" RETRIED="$scratch/retried"
    export XDG_CACHE_HOME="$scratch/cache" XDG_DATA_HOME="$scratch/data"
    "$scratch/controller-test" "$dir"
}

case "${1:-}" in
    fixtures) fixtures "$2" ;;
    run) run "$2" "$3" "$4" ;;
    *) echo "Usage: $0 fixtures DIR | run DIR CONTROLLER_TEST CODEC_BIN" >&2; exit 2 ;;
esac
