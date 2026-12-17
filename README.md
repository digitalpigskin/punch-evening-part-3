# punch-evening-part-3

A native PC **static recompilation** of an original Xbox title for Linux and Windows. The game's
x86 code is translated to C++ at build time and runs on the
[XboxXBERecomp](https://github.com/digitalpigskin/XboxXBERecomp) host runtime: Vulkan graphics on
Linux and Windows, an optional Direct3D 12 renderer on Windows, and SDL3 windowing, input and
audio. It is not an emulator.

> [!IMPORTANT]
> **This repository contains no game code or game assets.** You must own the game and supply your
> own disc image. The build reads your copy and generates the translated code locally; generated
> code is never committed or distributed.

> [!WARNING]
> **Early bring-up.** The game does not run yet. See [docs/status.md](docs/status.md).

## Supported disc

| | |
| --- | --- |
| Platform | Original Xbox |
| Region | USA / NTSC-U |
| Title ID | `45410086` |
| `default.xbe` SHA-1 | `347d3fbfbedcc4ecc25608c82add05b48037b0ef` |

Other regions and revisions are not supported.

## Status

| Area | State |
| --- | --- |
| Build | Host tools on Linux and Windows. XDK 5849 symbols resolved: 172 of 240 functions, 12 of 12 data. |
| Game | Not yet booting. |
| Graphics | Vulkan (Linux, Windows); Direct3D 12 (Windows). |
| Audio | DirectSound through SDL3. |
| Input | Gamepads through SDL3. |

Details and open work: [docs/status.md](docs/status.md).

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

## Tested on

| | |
| --- | --- |
| CPU | AMD Ryzen 5 5600X |
| GPU | AMD Radeon RX 6800 (Vulkan) |
| OS | Linux (x86-64) |

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) first. In short: no game data, no generated code and no
decompiler output, ever. Security issues: [SECURITY.md](SECURITY.md).

## Acknowledgements

Built on [XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp) by TGP482 and its contributors.
Earlier community ports by [djultra64](https://github.com/djultra64) and
[Oxide-Shift](https://github.com/Oxide-Shift) showed what was possible; no code from them is used.

## License

The project's own code is licensed under the [GNU General Public License v3.0](LICENSE). The SDK
keeps its own license. This is an unofficial, non-commercial fan project and is not affiliated
with or endorsed by the game's publisher or developer.
