#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compare the known timecode/flash/tone source against a real controller export.

Pass SOVACUT_TEST_CLIP=/new/path/clip.mp4 to tests/controller.sh run, then use
python3 tests/controller-timing.py FIXTURE_DIRECTORY /new/path/clip.mp4
on a host with full FFmpeg. Input and output have the same portrait orientation.
"""
from array import array
from pathlib import Path
import subprocess
import sys


def decode(video, *args):
    return subprocess.check_output(["ffmpeg", "-v", "error", "-i", video, *args, "-"])


def check(test, why):
    if not test:
        raise SystemExit(why)


fixtures, exported = map(Path, sys.argv[1:])
source = fixtures / "Тест ролика.mp4"
frame = 180 * 320
pixels = ["-pix_fmt", "gray", "-f", "rawvideo"]
reference = decode(source, "-ss", "8.1", "-frames:v", "7", *pixels)
actual = decode(exported, "-frames:v", "61", *pixels)
check(len(reference) == 7 * frame and len(actual) == 61 * frame, "Truncated frames")
errors = [
    sum(abs(a - b) for a, b in zip(reference[i:i + frame], actual[:frame])) / frame
    for i in range(0, len(reference), frame)
]
nearest = errors.index(min(errors))
check(nearest == 3 and errors[nearest] < 4, f"Unexpected first frame. Errors {errors}")
flashes = [
    i // frame for i in range(0, len(actual), frame)
    if sum(actual[i:i + frame]) > 245 * frame
]
check(flashes == [54, 55, 56], f"Unexpected flash frames {flashes}")
samples = array("h", decode(exported, "-ac", "1", "-ar", "48000", "-f", "s16le"))
if sys.byteorder == "big":
    samples.byteswap()
tone = next((i / 48000 for i, amplitude in enumerate(samples) if abs(amplitude) >= 3000), -1)
check(abs(tone - flashes[0] / 30) < 1 / 30, f"Audio/video mismatch at {tone:.4f} s")
print(f"First frame 8.200 s, flash {flashes[0] / 30:.4f} s, tone {tone:.4f} s")
