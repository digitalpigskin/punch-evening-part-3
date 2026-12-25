# punch-evening-part-3

A native PC **static recompilation** of *Fight Night Round 3* for the original Xbox (USA), for Linux
and Windows. The game's x86 code is translated to C++ at build time and runs on the
[XboxXBERecomp](https://github.com/digitalpigskin/XboxXBERecomp) host runtime: Vulkan graphics on
Linux and Windows, an optional Direct3D 12 renderer on Windows, and SDL3 windowing, input and
audio. It is not an emulator.

> [!IMPORTANT]
> **This repository contains no game code or game assets.** You must own the game and supply your
> own disc image. The build reads your copy and generates the translated code locally; generated
> code is never committed or distributed.

## Supported disc

| | |
| --- | --- |
| Game | *Fight Night Round 3* |
| Platform | Original Xbox |
| Region | USA / NTSC-U |
| Title ID | `45410086` |
| `default.xbe` SHA-1 | `347d3fbfbedcc4ecc25608c82add05b48037b0ef` |

Other regions and revisions are not supported.

## Status

| Area | State |
| --- | --- |
| Build | Linux and Windows. |
| Game | Full fights in Play Now, ESPN Classic, Hard Hits and Career, one and two players, at 60 fps. |
| Menus | A startup menu for settings and choosing the disc; an in-game menu (F1, or both sticks held in). |
| Graphics | Vulkan (Linux, Windows); Direct3D 12 (Windows). |
| Audio | All six channels of the game's mix, through SDL3. |
| Input | Gamepads through SDL3. |

Details and open work: [docs/status.md](docs/status.md).

## Download and play

[Releases](https://github.com/digitalpigskin/punch-evening-part-3/releases) have a package for
64-bit Linux (glibc 2.35 and libstdc++ from GCC 12 or newer) and for Windows 10 and 11. A package
holds no game code: the first time you choose Play, it builds the game from your own disc with the
compiler it carries. That takes a few minutes, longer on slower computers; later starts go
straight to the game.

1. Unpack the package and put your disc image (`.iso` or `.xiso`) in its `assets` folder.
2. Run `PunchEvening` (`PunchEvening.exe` on Windows) and choose Play.

The `README.txt` in the package covers controls, settings and where logs go.

## Building

You need clang, CMake 3.25+, Ninja, Python 3 and Git. Linux also needs the Vulkan headers (fetched
by `dev-setup.sh` if missing). Windows needs the Visual Studio 2022 Build Tools (C++ workload) and
the Vulkan SDK.

```sh
git clone --recurse-submodules https://github.com/digitalpigskin/punch-evening-part-3.git
cd punch-evening-part-3
./scripts/dev-setup.sh
# put your disc image (.iso or .xiso) in assets/
./build.sh
```

On Windows, run `.\build.ps1` from PowerShell instead.

The first build extracts `default.xbe` from your image, writes `config/game.toml` if it is missing,
and recompiles the image. Output goes to `out/build/<preset>/`.

### Distributable build

The `linux-dist` and `dist` presets (`XBE_SPLIT_IMAGE`) build an executable that holds no game code
and needs no disc to build. On its first start it builds the game from the player's own disc with a
bundled clang and lld, and keeps the result in `module/` beside it. The
[release workflow](.github/workflows/release.yml) packages these for Linux and Windows.

## Tested on

| CPU | GPU | RAM | OS | Result |
| --- | --- | --- | --- | --- |
| AMD Ryzen 5 5600X | AMD Radeon RX 6800 | 32 GB | Linux | Full fights in Play Now, ESPN Classic, Hard Hits and Career at 60 fps (Vulkan). The release package's first start: 53 s. |
| Intel Core i7-6700K | NVIDIA GeForce RTX 3060 12 GB | 16 GB | Linux | Scripted fight at 60 fps (Vulkan). |
| Steam Deck (AMD Custom APU 0405) | Integrated (RADV) | 16 GB | SteamOS 3.9 | The Linux release package, unchanged: first start 132 s, then a scripted fight at 60 fps. Played by hand in Gaming Mode with the built-in controls. |
| AMD Ryzen 3 PRO 2200G | AMD Radeon Vega 8 (integrated) | 8 GB | Windows 11 | Scripted fight at 60 fps on Vulkan and Direct3D 12; the startup and in-game menus. The release package's first start: about 7 minutes. |

Details: [docs/status.md](docs/status.md).

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) first. In short: no game data, no generated code and no
decompiler output, ever. Security issues: [SECURITY.md](SECURITY.md).

## Acknowledgements

Built on [XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp) by TGP482 and its contributors.
Earlier community ports by [djultra64](https://github.com/djultra64) and
[Oxide-Shift](https://github.com/Oxide-Shift) showed what was possible; no code from them is used.

## License

The project's own code is licensed under the [GNU General Public License v3.0](LICENSE). The SDK
keeps its own license.

This is an unofficial, non-commercial fan project. It is not affiliated with, endorsed by, or
sponsored by Electronic Arts, EA Sports or Microsoft. *Fight Night Round 3* and all other
trademarks belong to their respective owners. The game is named only to say which disc the build
works with; no logos or artwork are used.
