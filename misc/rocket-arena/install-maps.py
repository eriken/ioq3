#!/usr/bin/env python3
"""Make Rocket Arena 3's maps playable in the base game's Rocket Arena mode.

Reads an installed copy of the RA3 mod and writes one pk3 into baseq3 with:
  - each RA3 map pk3's files, except any file the base game already has
    (some RA3 maps carry copies, one an older version of a base shader file
    that would break base maps);
  - shaders from those left-out shader files that the base game lacks;
  - bot navigation (maps/*.aas) from zz-ioq3-rocket-arena-aas.pk3, if found
    (built with tools/make-aas.sh in ioq3-rocket-arena);
  - scripts/rocketarena.arena, which lists the maps under "Rocket Arena" in
    Skirmish.

Nothing of RA3's menus or game code is copied. RA3's files are not ours to
share: the pk3 is for the local install only.

usage: python3 -I install-maps.py [--ra3 DIR] [--baseq3 DIR]
"""
import argparse
import glob
import os
import re
import struct
import sys
import zipfile

HOME = os.path.expanduser('~/Library/Application Support/Quake3')
OUT_NAME = 'zz-rocket-arena-maps.pk3'


def shaders(text):
    """Map shader name (lowercase) -> its full text, from a .shader file."""
    out = {}
    text = re.sub(r'//[^\n]*', '', text)
    i, n = 0, len(text)
    while i < n:
        m = re.compile(r'\s*([^\s{}]+)\s*\{').match(text, i)
        if not m:
            break
        depth, j = 1, m.end()
        while j < n and depth:
            depth += {'{': 1, '}': -1}.get(text[j], 0)
            j += 1
        out[m.group(1).lower()] = text[m.start(1):j]
        i = j
    return out


def map_title(bsp):
    eo, el = struct.unpack_from('<ii', bsp, 8)
    world = re.search(r'\{([^{}]*)\}', bsp[eo:eo + el].decode('latin1'))
    keys = dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', world.group(1) if world else ''))
    return keys.get('message', '').replace('"', "'").strip()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--ra3', default=os.path.join(HOME, 'arena'))
    ap.add_argument('--baseq3', default=os.path.join(HOME, 'baseq3'))
    args = ap.parse_args()

    base_files, base_shaders = {}, set()
    for p in sorted(glob.glob(os.path.join(args.baseq3, 'pak*.pk3'))):
        with zipfile.ZipFile(p) as z:
            for name in z.namelist():
                base_files[name.lower()] = p
                if name.lower().endswith('.shader'):
                    base_shaders |= set(shaders(z.read(name).decode('latin1')))
    if not base_files:
        sys.exit(f'no pak*.pk3 in {args.baseq3}')

    map_pk3s = sorted(glob.glob(os.path.join(args.ra3, 'ra3map*.pk3')))
    if not map_pk3s:
        sys.exit(f'no ra3map*.pk3 in {args.ra3}')

    out_path = os.path.join(args.baseq3, OUT_NAME)
    tmp_path = out_path + '.tmp'
    written, skipped, arenas = set(), [], []
    with zipfile.ZipFile(tmp_path, 'w') as out:
        def add(name, data):
            if name.lower() in written:
                return
            written.add(name.lower())
            stored = name.lower().endswith(('.jpg', '.png'))
            out.writestr(name, data, zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED)

        for p in map_pk3s:
            pk3 = os.path.basename(p)[:-4]
            with zipfile.ZipFile(p) as z:
                for name in z.namelist():
                    if name.endswith('/'):
                        continue
                    data = z.read(name)
                    low = name.lower()
                    if low in base_files:
                        skipped.append(f'{pk3}: {name}')
                        if low.endswith('.shader'):
                            extra = {k: v for k, v in shaders(data.decode('latin1')).items()
                                     if k not in base_shaders}
                            if extra:
                                add(f'scripts/{pk3}_extra.shader',
                                    '\n\n'.join(extra.values()).encode('latin1') + b'\n')
                        continue
                    add(name, data)
                    if low.startswith('maps/') and low.endswith('.bsp'):
                        m = os.path.basename(name)[:-4]
                        arenas.append((m, map_title(data) or m))

        aas = os.path.join(args.ra3, 'zz-ioq3-rocket-arena-aas.pk3')
        if os.path.exists(aas):
            with zipfile.ZipFile(aas) as z:
                for name in z.namelist():
                    if name.lower().endswith('.aas'):
                        add(name, z.read(name))
        else:
            print('note: no bot navigation found; bots will stand still')

        arena_file = ''.join(f'{{\nmap "{m}"\nlongname "{t}"\ntype "ra3"\n}}\n\n'
                             for m, t in sorted(arenas, key=lambda a: a[0]))
        add('scripts/rocketarena.arena', arena_file.encode('latin1'))

    os.replace(tmp_path, out_path)
    print(f'wrote {out_path}: {len(arenas)} maps, {len(written)} files')
    for s in skipped:
        print(f'  left out (base game has it): {s}')


if __name__ == '__main__':
    main()
