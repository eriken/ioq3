# Contributing

This is a fork of [ioquake3](https://github.com/ioquake/ioq3) with one goal:
run _Quake III Arena_ and _Team Arena_ well on **Apple Silicon Macs**, with
the Vulkan renderer on Metal. Contributions that fit that goal are welcome.

## What this fork won't take

**Pull requests that add or restore support for other platforms will be
closed.** That includes Windows, Linux and other operating systems, Intel
Macs and Rosetta, and the OpenGL renderers. They were removed on purpose to
keep the fork small. For those, use [ioquake3](https://ioquake3.org), which
supports them all.

## Reporting a problem

Before opening an issue, check whether it also happens in ioquake3:

* **Only here, or only on macOS:** open an issue in this repository.
* **In ioquake3 too:** report it
  [upstream](https://github.com/ioquake/ioq3/issues), where a fix reaches
  everyone. Fixes are merged into this fork from there.

A good report says which release you're using (shown at the bottom of the
launcher), your Mac and macOS version, whether you're playing _Quake III
Arena_ or _Team Arena_, and the steps that cause the problem. For a crash,
attach the crash report from Console.app.

Questions are fine as issues too.

## Pull requests

* Keep each pull request to one change, and say why it's needed.
* Build it and play it before you submit; see "Building" in the README.
* Follow the style of the code around your change. Don't reformat code you
  aren't otherwise changing, so merging from upstream stays easy.
* Don't sign your changes with comments in the code; git records who wrote
  what.
* Most of the code is shared with ioquake3. If a change isn't specific to
  macOS or this fork, it probably belongs upstream instead.

## AI-assisted contributions

This fork is developed with the help of AI tools, and contributions made
with them are welcome here. You're responsible for what you submit: you
should understand it, have tested it, and be able to explain it.

**Note that ioquake3 doesn't accept AI-assisted contributions.** Work
developed here with AI tools can't be submitted upstream. If you find an
upstream bug this way, report it there and let its developers fix it.

## Releases

Releases are made by pushing a `v*` tag. Each one needs short, player-facing
notes in `docs/releases/<tag>.md` first; see
[docs/releases/README.md](docs/releases/README.md).

## License

Contributions are licensed under the GNU GPL v2, like the rest of the
engine; see `COPYING.txt`.
