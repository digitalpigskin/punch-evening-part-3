Punch Evening Part 3, build @VERSION@ (Windows x64)
===================================================

A PC port of a 2006 boxing game from the original Xbox, made by static recompilation. This
download holds no game data and no game code: you need your own disc image of the original Xbox
game (USA). On the first start the game is built from your disc, on your computer.

This is a public beta. Please report what doesn't work, with the log (see Problems).

Requirements
- 64-bit Windows 10 or 11.
- A 64-bit x86 CPU from 2009 or later (SSE4.2), and a GPU with a current Vulkan or Direct3D 12
  driver (Vulkan is the default; Settings > Renderer switches to Direct3D 12).
- About 1 GB of free memory and 1 GB of disk space for the first start.
- A controller (Xbox-style layout). The menus also work with a keyboard and mouse.

Set up
1. Put your disc image in the assets folder next to this file: move it, copy it or make a link
   to it. A full disc image or a trimmed xiso both work, named .iso or .xiso; the rest of the
   name doesn't matter. An extracted copy (default.xbe and the game's folders) also works.
2. Run PunchEvening.exe. If Windows SmartScreen warns about an unrecognised app, choose More
   info, then Run anyway: the program is not signed. The startup menu opens: Play starts the
   game. If it says no game was found, Choose Game finds your disc image anywhere on the
   computer.
3. The first time you choose Play, the game is built from your disc. A window shows how far it
   has got: a few minutes, longer on slower computers. Later starts go straight to the game.
   Closing the window stops the build; the next start carries on where it stopped. The built
   game is kept in the module folder; delete that folder to build it again.

Playing
- The game's own menus work as on the console: A selects, B goes back, Start pauses. Hold Y
  for Help; it closes when you let go. On the first start the game asks you to create a
  profile, as on the console.
- The menu: F1, or both thumbsticks pressed in for half a second, opens it over the game: Resume,
  Settings, Graphics and Quit to desktop. The startup menu has the same Settings and Graphics
  pages. Settings marked "After restart" are used from the next start.
- Settings > Interface: Auto opens the startup menu to suit the device (full screen on a PC
  handheld or in Steam Big Picture); Desktop, TV or Handheld chooses one.
- Quit: Quit to desktop in that menu, or closing the window (or Alt+F4); both ask first during
  play. On the game's main menu, holding L + R + Back + Start for half a second also quits.
- Settings are kept in settings.toml and saves in the hdd folder, both next to the game.

Known issues
- Integrated graphics are not expected to hold 60 fps at 4K with render scale at 100%. The
  suggested settings lower it to 50%; the 30 fps mode in Graphics also helps.

Problems
- Each start writes a new numbered log to the logs folder (punch-evening_001.log, then _002 ...).
  It says what it could not find or start, and what to do about it. The log names your system,
  CPU, memory and the game's folder; look it over before you share it.

Licenses
- LICENSE: this project's code (GNU GPL v3). LICENSE-SDK: the recompilation SDK (MIT).
- THIRD_PARTY.txt and the other license files: the libraries built into the program (SDL, Dear
  ImGui, toml++, stb), the DirectX Shader Compiler beside it, the Barlow fonts (SIL Open Font
  License 1.1), Microsoft's Visual C++ runtime (vcruntime140.dll, redistributed under its
  terms), and in the toolchain folder, the LLVM compiler and linker that build the game
  from your disc (Apache 2.0 with LLVM exceptions).

This is an unofficial, non-commercial fan project, not affiliated with or endorsed by the game's
publisher or developer.
