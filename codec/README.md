# SovaCut media tools

The package includes two separate command-line programs, FFmpeg and ffprobe
8.1.4, copyright the FFmpeg developers, built with GPL support. Both use a
static build of x264 0.164.3108 (revision 31e19f9), copyright the x264 project.
These builds use the GNU GPL version 2 or later. They are provided without
warranty. See the accompanying `ffmpeg` and `x264` directories for licenses
and credits. The source archives retain all upstream notices.

The matching SovaCut source bundle contains this directory, the build recipe
and both archives in `codec/sources`. The unmodified archives can also be
obtained directly from the [FFmpeg release server](https://ffmpeg.org/releases/ffmpeg-8.1.4.tar.xz)
and [Debian x264 source pool](https://deb.debian.org/debian/pool/main/x/x264/x264_0.164.3108+git31e19f9.orig.tar.gz).
The exact URLs, SHA-256 digests and compiler options are included in
`codec/build.sh`, also installed as `licenses/build-codecs.txt`.

Build on Ubuntu 24.04 ARM64 with `build-essential pkg-config xz-utils`.
If the archives are missing, install `curl ca-certificates` too. Only the
build step may fetch sources. The runtime has networking disabled.

```sh
JOBS=3 codec/build.sh "$PWD/dist" "$PWD/codec-work"
dist/bin/ffmpeg -version
dist/bin/ffprobe -version
```

For an Ubuntu amd64 host with `gcc-aarch64-linux-gnu libc6-dev-arm64-cross`,
set `CROSS_COMPILE=aarch64-linux-gnu-` before running the build script.
Run the binaries on ARM64. Install both the `bin` and `licenses` directories
from `dist` in the Click package. Distribute the matching source bundle
alongside the package.
