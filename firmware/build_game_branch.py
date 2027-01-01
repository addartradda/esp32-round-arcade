#!/usr/bin/env python3
"""Build the combined round-display arcade firmware image.

Compiles ESP32Game.ino (minimal runtime + game selection menu + Birds and Saws,
Pinballvania, Pixel Flight and Picoblox) into one address-free app image and
packages it into dist/ with a manifest.

Usage:
  python build_game_branch.py --cli arduino-cli
  python build_game_branch.py --cli arduino-cli --libraries /path/to/libraries
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent          # firmware/
REPO = ROOT.parent
SKETCH = ROOT / 'ESP32Game'
OUT = REPO / 'dist'
LABEL = 'ROUNDARCADE'
TITLE = 'Round Screen Arcade'
GAMES = ['Birds and Saws', 'Pinballvania', 'Pixel Flight', 'Picoblox']
FQBN = ('esp32:esp32:esp32s3:FlashSize=32M,'
        'PartitionScheme=app13M_data7M_32MB,PSRAM=opi,CDCOnBoot=cdc')
SLOT_SAFE_BYTES = 3040870


def prefix_maps(paths):
    variants = set()
    for raw in paths:
        if not raw:
            continue
        base = str(raw).rstrip('/\\')
        if not base:
            continue
        bases = {base, base.replace('\\', '/')}
        for b in list(bases):
            if len(b) >= 2 and b[1] == ':':
                # Windows paths can appear with either drive-letter case and with a leading slash.
                bases.add(b[0].swapcase() + b[1:])
                bases.add('/' + b)
                bases.add('/' + b[0].swapcase() + b[1:])
        for b in bases:
            variants.add(b)
    # GCC lets the last matching prefix map win; list shortest first so nested paths use the longest map.
    flags = []
    for v in sorted(variants, key=len):
        flags.append(f'-ffile-prefix-map="{v}"=/builder')
    return flags


def package(build_out: Path):
    app = (build_out / 'ESP32Game.ino.bin').read_bytes()
    if not app or app[0] != 0xE9:
        raise ValueError('Invalid ESP32 application image')
    if len(app) > SLOT_SAFE_BYTES:
        raise ValueError(f'app.bin too large: {len(app)} B')
    OUT.mkdir(parents=True, exist_ok=True)
    label = f'{LABEL}_app.bin'
    (OUT / label).write_bytes(app)
    manifest = {
        'title': TITLE,
        'games': GAMES,
        'target': 'ESP32-S3 360x360 round display (ST77916, CST816, QMI8658, 32MB flash / 8MB PSRAM)',
        'flashOffset': '0x10000',
        'appBytes': len(app),
        'sha256': hashlib.sha256(app).hexdigest(),
        'sha1': hashlib.sha1(app).hexdigest().upper(),
        'notes': ('Address-free app image; flash at 0x10000 only (never 0x0). '
                  'Boots into the game selection menu; double-click the power key in a game '
                  'returns to the menu; long-press the power key for 3 seconds on any screen '
                  'to open the power-off confirmation dialog.')
    }
    (OUT / f'{LABEL}_manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(f'[{LABEL}] {OUT / label}  {len(app)} B  sha256={manifest["sha256"]}')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--cli', default='arduino-cli')
    ap.add_argument('--jobs', type=int, default=4)
    ap.add_argument('--libraries', default='', help='optional extra Arduino libraries directory')
    ap.add_argument('--build-path', default='', help='optional build directory')
    ap.add_argument('--map-path', action='append', default=[], help='extra host path prefix to hide in binary strings')
    args = ap.parse_args()

    build_path = Path(args.build_path) if args.build_path else REPO / '.build' / 'build-roundarcade'
    build_out = REPO / '.build' / 'out-roundarcade'
    build_path.mkdir(parents=True, exist_ok=True)
    build_out.mkdir(parents=True, exist_ok=True)

    maps = [str(REPO), str(Path.home())]
    if args.libraries:
        maps.append(str(Path(args.libraries).resolve()))
    maps.extend(args.map_path)
    flags = prefix_maps(maps)
    (REPO / '.build').mkdir(parents=True, exist_ok=True)
    flag_file = REPO / '.build' / 'prefix_flags.txt'
    # Response files need escaped backslashes so Windows paths match the compiler's source spelling.
    flag_file.write_text('\n'.join(f.replace('\\', '\\\\') for f in flags) + '\n', encoding='utf-8')
    flag_arg = '@' + str(flag_file).replace('\\', '/')

    cmd = [args.cli, 'compile', '--jobs', str(args.jobs), '--fqbn', FQBN,
           '--build-path', str(build_path), '--output-dir', str(build_out),
           '--build-property', 'compiler.c.extra_flags=' + flag_arg,
           '--build-property', 'compiler.cpp.extra_flags=' + flag_arg]
    if args.libraries:
        cmd += ['--libraries', str(Path(args.libraries).resolve())]
    cmd.append(str(SKETCH))
    subprocess.run(cmd, check=True)
    package(build_out)


if __name__ == '__main__':
    main()
