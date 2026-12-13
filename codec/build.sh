#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

if (( $# < 1 || $# > 2 )); then
    echo "Usage: $0 PREFIX [WORK_DIR]" >&2
    exit 2
fi
root=$(cd -- "$(dirname -- "$0")" && pwd)
prefix=$(realpath -m -- "$1")
work=$(realpath -m -- "${2:-$prefix/../codec-work}")
mkdir -p "$work/sources"
build=$(mktemp -d "$work/build.XXXXXXXX")
trap 'rm -rf -- "$build"' EXIT
jobs=${JOBS:-$(nproc)}
export LC_ALL=C

# Prefer the unmodified tarballs included in the release source bundle.
unpack() {
    local package=$1 digest=$2 url=$3 file=${3##*/}
    local archive="$root/sources/$file"
    if [[ ! -f $archive ]]; then
        archive="$work/sources/$file"
        if [[ ! -f $archive ]]; then
            curl -fsSL --retry 3 "$url" -o "$build/download"
            echo "$digest  $build/download" | sha256sum --check
            mv "$build/download" "$archive"
        fi
    fi
    echo "$digest  $archive" | sha256sum --check
    mkdir "$build/$package"
    tar -xf "$archive" -C "$build/$package" --strip-components=1 --no-same-owner
}

unpack x264 41606cb8e788a7f8c4514290646d4ba5c7bc68d9e1ccd1a73f446a90546913eb \
    https://deb.debian.org/debian/pool/main/x/x264/x264_0.164.3108+git31e19f9.orig.tar.gz
unpack ffmpeg 8155bdaf6640bfcec206d543a152832d1737a225eb64edf7d9e4f912f0f04bac \
    https://ffmpeg.org/releases/ffmpeg-8.1.4.tar.xz

x264_flags=()
ffmpeg_flags=()
if [[ -n ${CROSS_COMPILE:-} ]]; then
    x264_flags=(--host=aarch64-linux-gnu --cross-prefix="$CROSS_COMPILE")
    ffmpeg_flags=(--enable-cross-compile --target-os=linux --arch=aarch64
                  --cross-prefix="$CROSS_COMPILE" --pkg-config=pkg-config)
elif [[ $(uname -m) != aarch64 ]]; then
    echo "Set CROSS_COMPILE=aarch64-linux-gnu- to cross-compile for ARM64" >&2
    exit 2
fi

cd "$build/x264"
./configure "${x264_flags[@]}" --prefix="$build/libs" --enable-static --enable-pic \
    --disable-cli --disable-opencl --bit-depth=8 --chroma-format=420
make -j"$jobs" install

cd "$build/ffmpeg"
# Restrict discovery to the pinned static x264, even with other SDKs installed.
unset PKG_CONFIG_PATH PKG_CONFIG_SYSROOT_DIR
export PKG_CONFIG_LIBDIR="$build/libs/lib/pkgconfig"
./configure "${ffmpeg_flags[@]}" --disable-autodetect --disable-network --disable-debug \
    --disable-doc --disable-ffplay --disable-avdevice --disable-everything \
    --enable-gpl --enable-static --disable-shared --enable-pic --enable-libx264 \
    --pkg-config-flags=--static --enable-protocol=file,pipe \
    --enable-demuxer=mov,matroska --enable-muxer=mp4,image2,image2pipe \
    --enable-parser=h264,aac --enable-decoder=h264,aac \
    --enable-encoder=libx264,aac,mjpeg --enable-bsf=aac_adtstoasc \
    --enable-filter=scale,setsar,format,fps,trim,atrim,aresample,aformat,transpose,hflip,vflip,rotate,select,setpts,asetpts,pad,crop
make -j"$jobs" ffmpeg ffprobe
install -Dm755 -t "$prefix/bin" ffmpeg ffprobe
install -Dm644 -t "$prefix/licenses/ffmpeg" CREDITS LICENSE.md COPYING.*
install -Dm644 -t "$prefix/licenses/x264" ../x264/AUTHORS ../x264/COPYING
install -m644 "$root/README.md" "$prefix/licenses/CODECS.md"
install -m644 "$root/build.sh" "$prefix/licenses/build-codecs.txt"
