# ioq3 for Apple Silicon

An unofficial fork of [ioquake3](https://github.com/ioquake/ioq3) that runs
_Quake III Arena_ on Apple Silicon Macs, with a Vulkan renderer on Metal
through MoltenVK. It's one game: _Team Arena_'s maps and game types and a
Rocket Arena mode are built in.

<p align="center">
  <img src="docs/images/launcher.png" width="720"
       alt="The ioquake3 launcher: game data found and a Play button">
</p>

**This is not ioquake3.** Nearly everything here is the work of the ioquake3
project and its contributors, and of id Software before them. This fork takes
their engine, merges a few changes that are still pending upstream, and trims
it down to one modern platform. If you want the official engine, or support
for Windows, Linux or other systems, use
[ioquake3](https://ioquake3.org) instead.

## What's different from ioquake3

* **Apple Silicon only.** Native arm64 builds for macOS 11 or later. Windows,
  Linux, BSD, Emscripten, Intel and other CPU support has been removed.
* **Vulkan only.** The renderer from vkQuake3 (upstream
  [#861](https://github.com/ioquake/ioq3/pull/861)) runs on Metal through a
  bundled copy of [MoltenVK](https://github.com/KhronosGroup/MoltenVK). The
  OpenGL renderers are gone.
* **Upstream changes merged early**, including SDL 3
  ([#749](https://github.com/ioquake/ioq3/pull/749)) and QVM memory access
  sanitization ([#524](https://github.com/ioquake/ioq3/pull/524)), plus
  [#285](https://github.com/ioquake/ioq3/pull/285),
  [#487](https://github.com/ioquake/ioq3/pull/487),
  [#600](https://github.com/ioquake/ioq3/pull/600),
  [#639](https://github.com/ioquake/ioq3/pull/639),
  [#695](https://github.com/ioquake/ioq3/pull/695),
  [#727](https://github.com/ioquake/ioq3/pull/727),
  [#822](https://github.com/ioquake/ioq3/pull/822),
  [#826](https://github.com/ioquake/ioq3/pull/826) and
  [#868](https://github.com/ioquake/ioq3/pull/868).
* **macOS polish.** Full-resolution rendering on Retina displays with console
  text scaled to match, gamma and overbright applied in a final pass (so the
  game is as bright as the original and gamma changes take effect at once),
  and no startup stall waiting on the microphone permission prompt (voice
  capture is off until you turn it on).
* **A launcher.** `ioquake3.app` opens a small launcher that imports the game
  data from your GOG or Steam copy and starts the game. The game, the
  dedicated server and the game code all live inside the one app.
* **Team Arena built in.** If you own _Team Arena_, there's no separate game
  to start: its maps, models, weapons, power-ups and bots load into
  _Quake III Arena_. Its game types, One Flag CTF, Overload and Harvester,
  are in Skirmish with its team maps, and the HUD shows their status
  (obelisk health, the white flag, the skulls you carry). Tournament gains
  its four duel maps, which are also a bonus tier of the single player
  ladder, unlocked by beating the final.
* **Rocket Arena.** A Skirmish game type on Rocket Arena 3's maps: each map
  holds several arenas where two sides fight with a full loadout, the winners
  stay and the losers queue. Arenas are made for 1v1 to 4v4; those for
  2v2 or more play red against blue teams, and take more if you add bots. The
  maps aren't in the app: the launcher's **Install** button downloads
  Rocket Arena 3 (freely distributable, mirrored at
  [eriken/rocket-arena-3](https://github.com/eriken/rocket-arena-3)) and
  builds them, bot navigation included. Maps with external lightmaps, as
  some of them have, are lit properly.
* **Smarter bots.** The bots run Ted Vessenes' BrainWorks AI in place of
  id's: they aim like players (with reaction time and tracking error, not
  perfect aim plus random jitter), dodge, track item respawns, weigh fights
  by how likely they are to win them, and pick weapons by measured accuracy
  at each range. Lower skills are weaker aim and judgment instead of a
  health handicap. It works in every game type, Rocket Arena included.
* **No mods.** _Team Arena_ and Rocket Arena are built in instead, so
  there's no Mods menu, and `fs_game` and `fs_basegame` are ignored.
* **A leaner menu.** Options that only applied to OpenGL or other platforms
  are removed, as are the leftover PunkBuster switches and the single player
  Reset button. Pure Server only shows when you host a multiplayer game. The
  game skips the intro movies, starts at the main menu and quits without the
  credits screens.
* **More settings in the menu.** System Setup > Graphics has V-Sync, Max FPS,
  Brightness, Anisotropic Filter and Anti-aliasing (MSAA), and Game Options has Field of View. With
  V-Sync on, the game runs at the display's refresh rate and ignores Max FPS.
  Textures always use trilinear filtering.
* **No Screen Size option.** The view always fills the screen
  (`cg_viewsize` is locked at 100), the Display page is gone, and the
  `sizeup` and `sizedown` binds are ignored.
* **Game code built with the engine is used offline.** The `ui`, `cgame` and
  `qagame` modules built from this source take priority over the ones in the
  game's pk3 files, except on pure servers.

Multiplayer still uses the standard Quake III protocol (71), so you can join
plain Quake III servers. Servers that run a mod can't be joined, since mods
aren't supported.

## Playing

You need the game data from a copy of _Quake III Arena_ you own (for example
from GOG or Steam). The data isn't free, only the engine source is.

1. Download the DMG from this repository's
   [Releases](https://github.com/eriken/ioq3/releases) page and drag
   `ioquake3.app` to `/Applications`.
2. Open it. The first time, it walks you through getting the game data from
   your copy into `~/Library/Application Support/Quake3`:
   * **GOG:** point it at the Windows installer (`setup_quake3_….exe`) or
     the folder it's in, and it unpacks the game files with
     [innoextract](https://constexpr.org/innoextract/).
   * **Steam:** it gives you a [SteamCMD](https://developer.valvesoftware.com/wiki/SteamCMD)
     command to download the Windows version in Terminal, then imports it.
   * **Game files you already have:** pick the folder that holds `baseq3`,
     and `missionpack` if you own _Team Arena_.

   innoextract and SteamCMD come from [Homebrew](https://brew.sh); the
   launcher shows the commands to install them.
3. Click **Play**.
4. Optionally, click **Install** under Rocket Arena. It downloads the
   Rocket Arena 3 mod and builds its maps, which takes a few minutes. With
   the mod already in an `arena` folder beside `baseq3`, it uses that.

Releases are signed with a Developer ID and notarized by Apple, so macOS
opens them without a security warning.

Your settings, saved games and downloads are kept in
`~/Library/Application Support/Quake3`. The dedicated server is
`ioquake3.app/Contents/MacOS/ioq3ded`; give it your game data with
`+set fs_datapath <folder>` unless the data is in that folder too.

## Building

You need an Apple Silicon Mac with the Xcode Command Line Tools, plus CMake
and Ninja (for example `brew install cmake ninja`).

```sh
git clone https://github.com/eriken/ioq3.git
cd ioq3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The app ends up at `build/Release/ioquake3.app`: the SwiftUI launcher
(`code/launcher`), with the game in `Contents/Helpers`, the dedicated server
in `Contents/MacOS` and the game modules in `Contents/Resources`. The launcher
needs the Ninja (or Xcode) generator; configure with
`-DBUILD_MACOS_LAUNCHER=OFF` for the plain game app. To build the DMG, run
`cpack --config build/CPackConfig.cmake -B build/installer`.

The bundled SDL 3 and MoltenVK binaries are in `code/thirdparty/libs/macos`.
`misc/macos/build-macos-sdl.sh` and `misc/macos/fetch-macos-moltenvk.sh`
rebuild them, at the versions set in `misc/lib-versions.sh`. Build options
such as `BUILD_SERVER`, `BUILD_GAME_QVMS` and `USE_VOIP` are listed at the top
of `CMakeLists.txt`.

Builds you make yourself aren't signed, which is fine on the Mac that built
them. To sign a local build, see `docs/macos-codesign-notarization.txt`.

Pushing a `v*` tag (for example `v1.0.0`) runs the GitHub Actions workflow,
which builds the DMG, signs it and everything in it with a Developer ID,
notarizes it with Apple and publishes it as a release. Each release needs
short notes in `docs/releases/<tag>.md` first; see
`docs/releases/README.md`. The signing
credentials are repository secrets, so a fork of this repository builds an
unsigned DMG until it adds its own. The same document covers setting them up.

## More documentation

* [ioquake3's README](https://github.com/ioquake/ioq3#readme): the full list
  of cvars and commands, and notes on standalone games and the QVM tools.
  Most of it applies here too; what it says about mods doesn't.
* `docs/vulkan-readme.md`: the Vulkan renderer and its settings.
* `misc/rocket-arena/README.md`: Rocket Arena's rules and building its map
  pack.
* `docs/voip-readme.txt`: built-in voice chat.
* `docs/id-readme.txt`: id Software's readme from the original source release.
* The [ioquake3 Player's Guide](https://ioquake3.org/help/players-guide/) and
  [SysAdmin Guide](https://ioquake3.org/help/sys-admin-guide/).

## Reporting problems

If something is broken here but works in ioquake3, or only affects macOS,
open an issue in this repository. Everything else belongs upstream at
[ioquake/ioq3](https://github.com/ioquake/ioq3/issues), where fixes reach
everyone. See `CONTRIBUTING.md` before sending a pull request (support for
other platforms, including Intel Macs, won't be accepted) and `SECURITY.md`
for security problems.

## License

The engine source is licensed under the GNU GPL v2 or later; see
`COPYING.txt`. The bot AI (`code/game/ai_*`) comes from BrainWorks, released
under the GNU GPL v3, so the game code built with it (qagame) is
distributed under the GPL v3; see `COPYING-GPL3.txt`. The _Quake III_ game
data is not covered by these licenses and isn't included.

## Credits

This fork exists because of:

* **id Software**, who released the Quake III Arena source code.
* **The ioquake3 project**: maintainers Tim Angus and Jack "Mr. Nuclear
  Monster" Slater; former maintainers James Canete, Ludwig Nussel, Thilo
  Schulz, Tony J. White and Zack Middleton; and significant contributors
  Ryan C. Gordon, Andreas Kohn, Joerg Dietrich, Stuart Dalton, Vincent S.
  Cojot, optical, Aaron Gyes, surrealchemist and many others.
* **Ted Vessenes**, author of the BrainWorks bot AI.
* **vkQuake3**, the source of the Vulkan renderer, and runlevel5, who brought
  it to ioquake3.
* The authors of the upstream pull requests merged here, among them timangus
  (SDL 3), elasota, mickael9, Calinou, WofWca, Saint146, LegendaryGuard,
  bilgincoskun, smallmodel, metaq3 and rdntcntrl.
* **The Khronos Group** for MoltenVK and the Vulkan headers, and the
  **SDL** developers.
