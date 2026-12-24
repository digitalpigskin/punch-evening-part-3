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

## Driving the game without a controller

- `PE3_PAD_SCRIPT=<file>`: timed presses on port 0, lines of `seconds buttons [seconds held]`.
- `PE3_PAD_CMD=<file>`: write `buttons [seconds held]` to the file and it is pressed once, then the
  file is removed. `CAPTURE` in place of buttons saves the next frame as F3 does. Combine it with `XBE_CAPTURE_DIR` and `XBE_VK_CAPTURE_EVERY` to look at a frame
  and choose the next press.

Buttons are joined by `+`: `UP DOWN LEFT RIGHT START BACK A B X Y BLACK WHITE LT RT`, `LTH RTH`
(thumbstick clicks), `LS`/`LSU LSD LSL LSR` (left stick) and `RSU RSD RSL RSR` (right stick, which
throws punches). Start the buttons with `P2+` to press them on the second controller, which is
connected from the first such press. `NAME=level` presses partway: `LT=128` (analog buttons 0-255,
stick axes -32767 to 32767).
Menus sample input slowly; hold presses for about 0.4 s.

## Frame rate

- `show_fps = true` in `settings.toml` beside the executable draws the presented frame rate in the
  top right corner of a windowed run (including `scripts/run-headless.sh`, which uses gamescope).
  Runs with `XBE_HEADLESS=1` present offscreen and draw no overlay.
- `XBE_PERF=1` logs the rate once a second. `XBE_VK_TRACE_PACING=1` logs frame-time statistics once
  a second and each present slower than 20 ms with what that frame did.
- Periodic frame captures (`XBE_VK_CAPTURE_EVERY`) cost a frame now and then; leave them off when
  measuring pacing.

## Quitting with a controller

- Anywhere in the game, both stick clicks held for half a second (or F1) open the in-game menu; its Quit to
  desktop asks first, then logs "game: quit to desktop from the in-game panel" and "Exit (0)". Test pad
  check (`XBE_TEST_PADS_CMD`): `leftstick+rightstick` for 0.9 s logs "app: paused"; B logs "app: resumed".
- On the main menu, L + R (the triggers, or the bumpers: White and Black) + Back held, then Start
  held with them for half a second, ends the game as closing the window does (log: "quit: L + R +
  Back + Start held on the main menu", then "Exit (0)"). While L + R + Back are held there, Start and Back are kept from the game, so a short
  press doesn't pick Play Now. A row under the main menu's "(A) SELECT (Y) HELP" shows the four
  buttons and EXIT. The combo does nothing and the row isn't shown on other screens, in a fight or
  paused. Pad script check: `LT+RT+BACK+START 0.30` on the main menu stays there,
  `LT+RT+BACK+START 0.80` quits.

## Startup menu and texture packs

- The startup menu opens before the game: Play, Choose Game, Settings, Graphics, Exit. It is the
  only settings menu; the game window has none. It is the SDK's menu (`sdk/runtime/menu`) in the
  Ringside theme (`src/launcher/launcher.cpp`). D-pad or arrow keys move, left/right changes a
  value, A or Enter chooses, B or Esc goes back; the mouse works too. Each change is saved to
  `settings.toml` at once ("Saved" shows top right) and used when Play starts the game. Exit, and
  the window's close button, ask first, then fade out. `XBE_NO_LAUNCHER=1`, `--game <path>` or a
  pad script (`PE3_PAD_SCRIPT`) goes straight into the game.
- On the first start the menu offers recommended settings for the machine (Use these / Choose
  myself); Graphics > Recommended settings offers them later. The answer is kept as `hardware_checked` in
  `settings.toml`: delete that line to see the offer again. The values are starting guesses, not
  yet measured in this game (`MakeRules` in `src/launcher/launcher.cpp`).
- Check with an SDK test pad: `XBE_TEST_PADS=1 XBE_TEST_PADS_CMD=<file>`, writing lines such as
  `1 dpdown 0.15`, `2 a 0.15`. Home, each screen, a changed value, the exit confirm and Play into
  the game's intro should all respond.
- Dump textures (`texture_dump = true`) writes each colour texture the game draws, once, to
  `textures/dump/<format>_<w>x<h>_<hash>.png` beside the executable. Texture pack
  (`texture_pack = true`) draws `textures/<anything>_<hash>.png` in their place, at any size. The
  hash is of the texture's contents, so names hold across runs. Vulkan only for now. Dumps and
  packs are game data: they stay out of the repository.
- `PE3_PAD_SCRIPT` fights need a saved profile. Without one the script stops at the profile name screen, which also runs at
  60 fps: check for `presentation interval 2` in the log (the entrances) or a captured frame before quoting a figure.
- Resolution (Desktop, 720p, 1080p, 1440p, 4K at 16:9: `width`/`height`) and render resolution
  (`render_percent`: 100, 75, 67, 50) apply at once.
- Temporal upscaling (`temporal_upscaling = true`, Vulkan and D3D12, applies on the next start, off with MSAA)
  draws the 3D scene a fraction of a pixel apart each frame and gathers the frames along the motion
  attachment at the output resolution. Check at 50% render: ropes and limbs come out smooth instead
  of stair-stepped, with no trails behind moving fighters.
- Frame rate 60 or 30 (`frame_lock` in settings.toml) applies at once. 30 draws and shows every second
  frame while the game keeps its full speed; `fps_cap = 30` would slow the game down instead.
