Punch Evening Part 3, test build @VERSION@ (Windows x64)
=====================================================

A PC port of a 2006 boxing game from the original Xbox, made by static recompilation. This
download holds no game data: you need your own disc image of the original Xbox game (USA).

This is a test build. Please report what doesn't work, with the log (see Problems).

Requirements
- 64-bit Windows 10 or 11.
- A 64-bit x86 CPU from 2009 or later (SSE4.2), and a GPU with a current Vulkan or Direct3D 12
  driver (Vulkan is the default; Settings > Renderer switches to Direct3D 12).
- A controller (Xbox-style layout). The startup menu also works with a keyboard and mouse.

Set up
1. Put your disc image in the assets folder next to this file: move it, copy it or make a link
   to it. A full disc image or a trimmed xiso both work, named .iso or .xiso; the rest of the
   name doesn't matter. An extracted copy (default.xbe and the game's folders) also works.
2. Run PunchEvening.exe. If Windows SmartScreen warns about an unrecognised app, choose More
   info, then Run anyway: test builds are not signed. The startup menu opens: Play starts the
   game. If it says no game was found, Choose Game finds your disc image anywhere on the
   computer.

Playing
- The game's own menus work as on the console: A selects, B goes back, Start pauses. On the first
  start the game asks you to create a profile, as on the console.
- Settings: in the startup menu, under Settings and Graphics (renderer, display, render scale,
  anti-aliasing, frame rate, texture packs). Changes save at once and are used when you press
  Play. There is no settings menu inside the game.
- Quit: on the game's main menu, hold L + R + Back + Start together for half a second. L and R
  are the triggers or the bumpers; the buttons are shown under the menu's button legend. This
  closes the whole program, as closing the window (or Alt+F4) does. From a fight, leave it
  first: Start, Throw in the Towel, Yes, then B twice back to the main menu.
- Settings are kept in settings.toml and saves in the hdd folder, both next to the game.

Known issues
- Y (Help) on the game's main menu does nothing.

Problems
- Each start writes a new numbered log to the logs folder (punch-evening_001.log, then _002
  ...). It says what it could not find or start, and what to do about it. The log names your
  system, CPU, memory and the game's folder; look it over before you share it.

Licenses
- LICENSE.txt: this project's code (GNU GPL v3). LICENSE-SDK.txt: the recompilation SDK (MIT).
- THIRD_PARTY.txt and licenses/: the libraries built into the program (SDL, Dear ImGui, toml++,
  stb and others), the DirectX Shader Compiler (dxcompiler.dll, used by the Vulkan renderer) and
  the Barlow fonts (SIL Open Font License 1.1).

This is an unofficial, non-commercial fan project, not affiliated with or endorsed by the game's
publisher or developer.
