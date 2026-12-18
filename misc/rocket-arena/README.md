# Rocket Arena

Rocket Arena is a Skirmish game type: pick it under Game Type and the map
list shows Rocket Arena 3's maps. Each map holds several arenas; in each,
two sides fight with a full loadout (rocket launcher up), the winning side stays and the losers
go to the back of the queue. During each round's countdown, fighters can
move but weapons don't fire; bots hold their spot, face their opponent
and ready a weapon for the range until "FIGHT!", then hunt down the other
side. They count the arena armor when judging how long a kill takes. In a match, `\arena` lists the arenas and
`\arena <n>` moves you to one; bots follow you.

While you wait your turn, the camera follows the fight and the screen
shows your place in line. To watch without taking turns, choose Sit Out in
the Esc menu (or `\sitout`); Join Fight puts you back at the end of the
line. Sitting out mid-fight loses the round for your side.

Each arena is made for a size, judged by its spawn points: 1v1 up to 7, 2v2
up to 15, 3v3 up to 29, 4v4 above that. In arenas made for 2v2 or more, add
more bots for bigger rounds: up to 8 a side, if there are spawn points for
everyone. With fewer players, sides shrink to fit. Skirmish adds random
bots for the arena picked under "Start In": enough for two sides of that
size, or three in a 1v1 arena so opponents rotate.

Arenas made for 2v2 or more have fixed red and blue teams that can't hurt
each other. Skirmish lists them like a team game: you and your teammates on
red, the opponents on blue, and each row's team can be changed. Every round
is red against blue, and the score boxes count each team's round wins.
Players the arena has no room for, or the other team can't match, wait in
their own team's line and come in when their team loses. In a match, `\team red` or `\team blue` switches team.
Anyone entering without a team joins the smaller one, and if everyone
waiting is on one team, the last to arrive moves over.
Older map packs lack the team sizes Skirmish reads; the launcher offers to
rebuild them.

## The map pack

The maps come from the Rocket Arena 3 mod. Its readme makes it freely
distributable as long as the readme goes with it unchanged, so the original
`ra3180.zip` is mirrored at
[eriken/rocket-arena-3](https://github.com/eriken/rocket-arena-3).

The launcher's **Install** button (code/launcher/RocketArena.swift) builds
`baseq3/zz-rocket-arena-maps.pk3` in `~/Library/Application Support/Quake3`
with the maps (minus files the base game already has), bot navigation, and
the Skirmish map list. It uses the mod's `.pk3` files from an `arena` folder
beside `baseq3` if there is one; otherwise it downloads `ra3180.zip` from
the mirror and checks it against the SHA-256 pinned in RocketArena.swift.
code/launcher/MapPack.swift builds the pack, running the bspc bundled in
the app's `Contents/Helpers`. It takes a few minutes.

`install-maps.py` does the same from the command line, for a build without
the launcher:

    python3 -I misc/rocket-arena/install-maps.py --bspc /path/to/bspc

Without `--bspc`, the script keeps the navigation from the pk3 it wrote
before; with none, bots stand still. Keep the two in step.

## bspc

bspc builds bot navigation (`.aas`) from a map. cmake/bspc.cmake builds it
into the launcher. To build it by hand, use
[TTimo/bspc](https://github.com/TTimo/bspc) with `bspc-macos.patch`, which
adds Apple Silicon support and two options:

- `BSPC_ALLOW_LEAK`: ra3map3 and ra3map7 have holes in their outer walls,
  which stock bspc refuses.
- `BSPC_WEAPONJUMP_ALL`: stock bspc only gives bots rocket jumps up to items
  and jump pads, and the arenas have none. With it, any floor area at least
  64 units across is a target, so bots can rocket jump onto ledges.

The launcher and install-maps.py set both. To build bspc:

    git clone https://github.com/TTimo/bspc && cd bspc
    git apply /path/to/ioq3/misc/rocket-arena/bspc-macos.patch
    touch .deps
    make RELEASE_CFLAGS=-O2 CC="clang -fsigned-char -Wno-error=implicit-function-declaration"

Known gaps: on ra3map12, bots can't reach some of arena 2's spawn spots.
