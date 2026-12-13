# Rocket Arena

Rocket Arena is a Skirmish game type: pick it under Game Type and the map
list shows Rocket Arena 3's maps. Each map holds several arenas; in each,
two players fight with a full loadout, the winner stays and the loser goes
to the back of the queue. In a match, `\arena` lists the arenas and
`\arena <n>` moves you to one; bots follow you.

The maps come from the Rocket Arena 3 mod, which isn't ours to share. To
play, install RA3 1.80 (`ra3180.zip`) into `arena/` in your Quake 3 folder
(only its `.pk3` files are needed), then build the map pack:

    python3 -I misc/rocket-arena/install-maps.py --bspc /path/to/bspc

This writes `baseq3/zz-rocket-arena-maps.pk3` with the maps (minus files
the base game already has), bot navigation, and the Skirmish map list.
Building navigation takes a few minutes. Without `--bspc`, the script keeps
the navigation from the pk3 it wrote before; with none, bots stand still.

## bspc

bspc builds bot navigation (`.aas`) from a map. Build it from
[TTimo/bspc](https://github.com/TTimo/bspc) with `bspc-macos.patch`, which
adds Apple Silicon support and the `BSPC_ALLOW_LEAK` option (ra3map3 and
ra3map7 have holes in their outer walls, which stock bspc refuses):

    git clone https://github.com/TTimo/bspc && cd bspc
    git apply /path/to/ioq3/misc/rocket-arena/bspc-macos.patch
    touch .deps
    make RELEASE_CFLAGS=-O2 CC="clang -fsigned-char -Wno-error=implicit-function-declaration"

Known gaps: on ra3map12, bots can't reach some of arena 2's spawn spots.
