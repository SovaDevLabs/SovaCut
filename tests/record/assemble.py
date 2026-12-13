#!/usr/bin/env python3
"""Build a silent portrait demo from the QA recorder's monotonic JPEG timestamps."""

import argparse
from pathlib import Path
import subprocess
import tempfile


def assemble(directory, output):
    duration = int((directory / 'done').read_text())
    frames = sorted(directory.glob('[0-9][0-9][0-9][0-9][0-9].jpg'))
    if len(frames) < 2:
        raise SystemExit('Not enough screenshots to encode the demo.')
    # Hold a late or dropped frame for its actual wall-clock duration. Repeat the
    # last image once so concat honors its duration even on a static screen.
    timeline = ['ffconcat version 1.0']
    for i, frame in enumerate(frames):
        start = int(frame.stem) if i else 0
        stop = int(frames[i + 1].stem) if i + 1 < len(frames) else duration
        if start >= stop:
            raise SystemExit('Unexpected screenshot timestamp.')
        timeline += [f'file {frame.name}', f'duration {(stop-start)/1000:.3f}']
    timeline += [f'file {frames[-1].name}']
    with tempfile.NamedTemporaryFile('w', dir=directory, suffix='.ffconcat') as listing:
        listing.write('\n'.join(timeline) + '\n')
        listing.flush()
        subprocess.run([
            'ffmpeg', '-hide_banner', '-loglevel', 'warning', '-nostdin', '-n',
            '-f', 'concat', '-i', listing.name, '-an', '-t', f'{duration/1000:.3f}',
            '-vf', 'fps=30,scale=720:1564:force_original_aspect_ratio=decrease:'
                   'force_divisible_by=2,pad=720:1564:(ow-iw)/2:(oh-ih)/2:color=0x15161A,'
                   'setsar=1,format=yuv420p',
            '-c:v', 'libx264', '-preset', 'fast', '-crf', '16',
            '-movflags', '+faststart', str(output),
        ], check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='Directory containing JPEGs and done')
    parser.add_argument('output', type=Path, help='New MP4 file')
    args = parser.parse_args()
    assemble(args.directory, args.output)
