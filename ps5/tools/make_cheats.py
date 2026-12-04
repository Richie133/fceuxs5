#!/usr/bin/env python3
# fceuxs5: packs libretro-database's NES cheats (cht/Nintendo - Nintendo Entertainment System/*.cht, CC BY-SA 4.0)
# into the file built into the app: frontend/assets/cheats/nes_cheats.z -- zlib-compressed text, one game a block:
#   "#<file name without .cht>\n" then "<description>\t<code>\n" per cheat.
# The file names are No-Intro names ("Super Mario Bros. 3 (USA)"), which is how the app finds a game's cheats.
#
# usage: make_cheats.py <libretro-database/cht/Nintendo - Nintendo Entertainment System> <out.z>
# SPDX-License-Identifier: GPL-3.0-or-later
import os, re, sys, zlib

src, out = sys.argv[1:3]
blocks, games, cheats = [], 0, 0
for name in sorted(os.listdir(src)):
    if not name.endswith('.cht'):
        continue
    text = open(os.path.join(src, name), encoding='utf-8', errors='replace').read()
    descs = dict(re.findall(r'^cheat(\d+)_desc\s*=\s*"(.*)"\s*$', text, re.M))
    codes = dict(re.findall(r'^cheat(\d+)_code\s*=\s*"(.*)"\s*$', text, re.M))
    lines = []
    for i in sorted(codes, key=int):
        code = codes[i].strip()
        if not code:
            continue
        desc = re.sub(r'[\t\r\n]', ' ', descs.get(i, '').strip()) or code
        lines.append(f'{desc}\t{code}')
    if lines:
        blocks.append('#' + name[:-4] + '\n' + '\n'.join(lines) + '\n')
        games += 1
        cheats += len(lines)
data = ''.join(blocks).encode('utf-8')
open(out, 'wb').write(zlib.compress(data, 9))
print(f'{games} games, {cheats} cheats, {len(data)} bytes -> {os.path.getsize(out)} bytes', file=sys.stderr)
