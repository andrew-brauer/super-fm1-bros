# Super FM-1 Bros

Play **Super Mario Bros.** and its ROM hacks on the [M-VAVE FM-1](https://thefirmwarehub.com/) pocket synth, with a
home screen, stage select, save states, a speedrun timer, 14 characters, cheats and a hidden piano.

**You bring the game.** No game, hack or Nintendo artwork is included, here or in the firmware you can download.

![The FM-1's screen before a game is added](docs/card.png)

## Get it

### → [Add your games on the web page](https://andrew-brauer.github.io/super-fm1-bros/)

1. Drop your own `.nes` file of the original Super Mario Bros. on the page, and any hacks you like.
2. Download the firmware it makes. It works in your browser; **your files are never uploaded**.
3. Back up your FM-1, then install the file with [M-Flasher](https://github.com/jvitkauskas/m-flasher): switch the FM-1
   on while holding REC, connect USB, choose the file.

The finished file contains your games, so please **don't share it**.

The firmware [without games](docs/firmware/super-fm1-bros.fwsc) works too: it shows how to add one, and the keys play a
simple synth meanwhile.

> **How well tested is it?** The first version (one game, no home screen) runs well on a real FM-1. This version has so
> far only been tested in simulators. Make a full backup first.

## Hacks

The page knows these and gives each its own stages, cheats and preview. Get them from their authors; no need to patch
or unzip anything.

| Hack | Author |
|---|---|
| [SMB Flow Plus](https://github.com/UnknownJoe796/SuperMarioBrosFlow) | UnknownJoe796 |
| [SMB Backtracking](https://github.com/Hanchstar/smb-backtracking) | Hanchstar |
| [Mario Vs. Hammer Bros](https://novixx.itch.io/hammermario) | Novixx |
| [Mario Goes Underground](https://w.itch.io/mario-goes-underground) | Anna Anthropy |
| [Super Mario Bros. '85](https://github.com/Calamitythedingus/SMB_85_patch) | Calamitythedingus |
| [HitboxMario](https://x.com/MarioBrothBlog/status/1767739932448117056) | kopper0625, from an idea by Supper Mario Broth |
| [SMB No Framerules](https://github.com/threecreepio/smb-noframerules) | threecreepio |

Other hacks of the original work too, if they still use its simple cartridge (mapper 0, 40 KB). Other small NES
games may work, without stage select, characters and timer. Up to 10 games fit.

## Controls

| NES | FM-1 |
|---|---|
| Left / Down / Up / Right | lowest F / G / G♯ / A |
| B (run, fire) / A (jump, choose) | highest F / highest G |
| Start / Select | PLAY / lowest A♯ |
| Move and choose in menus | turn and press SELECT |
| Home screen, and back to the game | HOME |
| Save / load, choose slot 1-3 | SAVE / REC, OCT− / OCT+ |
| Hidden piano | ARP on the home screen |
| Crop the picture, or show all of it | middle F |

- **Timer:** white counts for records, grey doesn't (cheats, a loaded state, two players).
- **Characters** change the looks only. They are drawn from other sprites in your own game file.
- **Cheats:** 11 are built in, and you can type three Game Genie codes of your own.
- **Piano:** the keys play the sound of the original's music over its drums. SELECT changes the song, PLAY the beat.

## Leaving again

Install any other `.fwsc` with M-Flasher, or restore your backup there. Holding REC at power-on works even if a firmware
doesn't start. This firmware can't read other firmwares' projects. It keeps its own choices, records and save states at
`0xFC000-0xFEFFF`.

## Build it yourself

You don't need this to play. The web page's work also runs from the command line, with Node 20 or later:

    node tools/make.mjs --out my-games.fwsc smb.nes hack.ips other-hack.zip

To change the firmware you need Python 3.11, and [fm1-base](https://github.com/tidelands/fm1-base) at commit 8b7e16b
with its submodule. Its `tools/setup_toolchain.sh` fetches the rest (on Linux).

    python fm1-base/tools/build.py app          # app/build/superfm1.fwsc, without games
    sh tools/build_player.sh                    # docs/player.wasm: the emulator that draws the page's previews

Then copy the `.fwsc` to `docs/firmware/super-fm1-bros.fwsc`. On Windows, set `JIELI_DOCKER=0` and `PYTHONUTF8=1`, and
apply `tools/fm1-base-windows.patch` to fm1-base.

| Folder | What it is |
|---|---|
| `app/` | the firmware: `nes.c` is the emulator, `menu.c` the home screen, `pack.c` finds the games |
| `docs/` | the web page; `pack.js` prepares the games, `fwsc.js` puts them into the firmware |
| `host/`, `tests/` | runs and checks it all on a PC |
| `tools/` | build helpers |

### Tests

    node tests/web_test.mjs                     # the page's code; needs no game
    node tools/check_clean.mjs                  # no game data in the repository

The others need your own game files:

    mkdir gen out
    node tools/make.mjs --pack games.pack smb.nes hacks/*
    FM1_PACK=games.pack python tools/pack_data.py gen/pack_data.h
    G="-O2 -Iapp -Igen app/nes.c app/launch.c app/looks.c app/pack.c"
    clang -O2 app/nes.c tests/cpu_test.c -o cpu_test
    for t in stage cheat look; do clang $G tests/${t}_test.c -o ${t}_test; done
    clang $G app/run.c tests/run_test.c -o run_test
    clang $G app/squeeze.c tests/state_test.c -o state_test
    clang $G app/{player,menu,draw,run,saves,squeeze,piano}.c host/host.c -o host_player
    python tests/menu_test.py host_player out

Each explains its options at the top. A firmware built with `FM1_PACK` set is the same, byte for byte, as the one the
web page makes.

## Limits

- NTSC and mapper 0 only, and no undocumented CPU instructions: some games and a few Game Genie codes won't work.
- A paused game is lost when the power goes off, unless you save it.

## Credits and licence

[MPL-2.0](LICENSE). Built on [fm1-base](https://github.com/tidelands/fm1-base) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp). [NOTICE.md](NOTICE.md) lists every part.

An unofficial fan project, not made, approved or supported by Nintendo or M-VAVE. Super Mario Bros. is a trademark of
Nintendo.
