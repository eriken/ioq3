#!/usr/bin/env python3
"""Make Rocket Arena 3's maps playable in the base game's Rocket Arena mode.

Reads an installed copy of the RA3 mod and writes one pk3 into baseq3 with:
  - each RA3 map pk3's files, except any file the base game already has
    (some RA3 maps carry copies, one an older version of a base shader file
    that would break base maps);
  - shaders from those left-out shader files that the base game lacks;
  - bot navigation (maps/*.aas): built with bspc when --bspc is given
    (see README.md), else kept from the pk3 this script wrote before;
  - scripts/rocketarena.arena, which lists the maps under "Rocket Arena" in
    Skirmish.

Nothing of RA3's menus or game code is copied. RA3's files are not ours to
share: the pk3 is for the local install only.

usage: python3 -I install-maps.py [--ra3 DIR] [--baseq3 DIR] [--bspc PATH]
"""
import argparse
import concurrent.futures
import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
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


def team_size(spawns):
    """Players per side for an arena with this many spawn points.

    Keep in step with TeamSizeForSpawns() in code/game/g_ra3.c, which plays
    the rounds; this copy tells Skirmish how many bots to add.
    """
    return 4 if spawns >= 30 else 3 if spawns >= 16 else 2 if spawns >= 8 else 1


def map_info(bsp):
    """(title, [arena names], [team sizes]) from a map's entities."""
    eo, el = struct.unpack_from('<ii', bsp, 8)
    ents = [dict(re.findall(r'"([^"]*)"\s+"([^"]*)"', e))
            for e in re.findall(r'\{([^{}]*)\}', bsp[eo:eo + el].decode('latin1'))]
    clean = lambda s: re.sub(r'[\\";]', '', s).strip()
    world = ents[0] if ents else {}
    count = int(world.get('arena', '0') or 0)
    names = [f'Arena {i}' for i in range(1, count + 1)]
    # each arena's spectator camera carries its name, as the game reads it
    for e in ents:
        if e.get('classname') == 'info_player_intermission' and e.get('message'):
            a = int(e.get('arena', '0') or 0)
            if 1 <= a <= count:
                names[a - 1] = clean(e['message'])[:31]
    spawns = [0] * count
    for e in ents:
        if e.get('classname') == 'info_player_deathmatch':
            a = int(e.get('arena', '0') or 0)
            if 1 <= a <= count:
                spawns[a - 1] += 1
    return clean(world.get('message', '')), names, [team_size(n) for n in spawns]


def build_aas(bspc, bsps, jobs):
    """Run bspc on each (name, bsp bytes); returns {name: aas bytes}."""
    work = tempfile.mkdtemp(prefix='ra3-aas-')
    # The arenas have no items, so BSPC_WEAPONJUMP_ALL (from bspc-macos.patch)
    # lets bots rocket jump to any floor
    env = dict(os.environ, BSPC_ALLOW_LEAK='1', BSPC_WEAPONJUMP_ALL='1')

    def one(item):
        name, data = item
        d = os.path.join(work, name)
        os.makedirs(d)
        bsp = os.path.join(d, name + '.bsp')
        with open(bsp, 'wb') as f:
            f.write(data)
        # -forcesidesvisible: without it bspc drops most of these maps.
        # ra3map3 and ra3map7 have holes in their outer walls; BSPC_ALLOW_LEAK
        # (from bspc-macos.patch) builds them anyway.
        with open(os.path.join(d, 'bspc.txt'), 'w') as log:
            subprocess.run([bspc, '-forcesidesvisible', '-bsp2aas', bsp, '-output', d],
                           cwd=d, env=env, stdout=log, stderr=subprocess.STDOUT)
        aas = os.path.join(d, name + '.aas')
        if not os.path.exists(aas):
            return name, None
        with open(aas, 'rb') as f:
            return name, f.read()

    out = {}
    try:
        with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
            for name, aas in pool.map(one, bsps):
                print(f'  bot navigation for {name}: {"ok" if aas else "FAILED"}', flush=True)
                if aas:
                    out[name] = aas
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--ra3', default=os.path.join(HOME, 'arena'))
    ap.add_argument('--baseq3', default=os.path.join(HOME, 'baseq3'))
    ap.add_argument('--bspc', help='bspc built with bspc-macos.patch; builds bot navigation')
    ap.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 2) - 2))
    args = ap.parse_args()
    if args.bspc and not os.access(args.bspc, os.X_OK):
        sys.exit(f'not executable: {args.bspc}')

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

    # bot navigation: build it, or keep what an earlier run put in the pk3
    aas = {}
    if args.bspc:
        bsps = []
        for p in map_pk3s:
            with zipfile.ZipFile(p) as z:
                bsps += [(os.path.basename(n)[:-4], z.read(n)) for n in z.namelist()
                         if n.lower().startswith('maps/') and n.lower().endswith('.bsp')]
        print(f'building bot navigation for {len(bsps)} maps (takes a few minutes)...', flush=True)
        aas = build_aas(os.path.abspath(args.bspc), bsps, args.jobs)
    elif os.path.exists(out_path):
        with zipfile.ZipFile(out_path) as z:
            aas = {os.path.basename(n)[:-4]: z.read(n) for n in z.namelist()
                   if n.lower().endswith('.aas')}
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
                        title, names, sizes = map_info(data)
                        arenas.append((m, title or m, names, sizes))

        for m, data in sorted(aas.items()):
            add(f'maps/{m}.aas', data)
        missing = sorted({a[0] for a in arenas} - set(aas))
        if missing:
            print(f'note: no bot navigation for {", ".join(missing)}; bots stand still there'
                  + ('' if args.bspc else ' (run with --bspc to build it)'))

        # "arenas" and "arena<n>" name the arenas for Skirmish's "Start In";
        # "teamsize<n>" says how many bots it adds. The first line marks
        # navigation built with rocket jumps, which the launcher checks for.
        arena_file = '// navigation: rocket jumps\n\n' if args.bspc else ''
        for m, t, names, sizes in sorted(arenas):
            arena_file += f'{{\nmap "{m}"\nlongname "{t}"\ntype "ra3"\narenas "{len(names)}"\n'
            arena_file += ''.join(f'arena{i} "{n}"\n' for i, n in enumerate(names, 1))
            arena_file += ''.join(f'teamsize{i} "{n}"\n' for i, n in enumerate(sizes, 1))
            arena_file += '}\n\n'
        add('scripts/rocketarena.arena', arena_file.encode('latin1'))

    os.replace(tmp_path, out_path)
    print(f'wrote {out_path}: {len(arenas)} maps, {len(written)} files')
    for s in skipped:
        print(f'  left out (base game has it): {s}')


if __name__ == '__main__':
    main()
