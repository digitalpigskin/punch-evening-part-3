# Testing

## Build

```sh
./scripts/dev-setup.sh
./build.sh                  # linux-release preset
./build.sh linux-relwithdebinfo
```

On Windows: `.\build.ps1` (or `.\build.ps1 -Preset debug`).

## Run

```sh
out/build/linux-release/PunchEvening              # with a window
scripts/run-headless.sh 30                        # gamescope headless, 30 seconds
XBE_HEADLESS=1 scripts/run-headless.sh 30         # offscreen, no swapchain
```

The launcher refuses SDL's dummy and offscreen video drivers; use `XBE_NO_LAUNCHER=1` or
`--game <path>` to start the game directly.

## Before a pull request

- CI builds the host tools on Linux and Windows and checks that no game data is tracked. It
  cannot run the game.
- For a runtime change, run the game locally through the affected screens and describe the check
  in the pull request. Runtime changes in the SDK are checked on both Linux and Windows.
- Periodic frame captures stall the next present; leave those frames out of timing numbers.
