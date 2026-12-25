# Status

## Supported image

`default.xbe` (USA, title `45410086`), SHA-1 `347d3fbfbedcc4ecc25608c82add05b48037b0ef`. Every
XDK library in the image is build 5849, so `config/game.toml` uses `xdk = 5849`.

## Bring-up

| Step | State |
| --- | --- |
| XDK symbols | 172 of 240 functions, 12 of 12 data found by `xbe_symbols`; `_setjmp3`, `longjmp`, `D3DDevice_BeginPush`, `D3DDevice_EndPush` and `D3DDevice_SetPalette` named by hand (the D3D three now have 5849 signatures in the SDK). |
| Recompile | 41,648 functions, 498 jump tables, 3 setjmp continuations. Builds on Linux. |
| Boot | Kernel, file system (disc image), D3D device on Vulkan, DirectSound. Loading screen draws and presents. |
| Startup menu | Before the game: Play, Choose Game (a file browser a controller can drive), Settings, Graphics, Exit, and on the first start an offer of recommended settings (starting guesses, measured here only for integrated graphics and the Steam Deck). The SDK's menu module in the Ringside theme. Checked on Linux with an SDK test pad: each screen, value changes saved to `settings.toml`, the exit confirm, Play into a fight. |
| In-game menu | F1, or both stick clicks held for half a second, pauses the game under Resume, Settings, Graphics and Quit to desktop (the startup menu's pages; a setting that applies on the next start says "After restart"). B or Esc resumes. Quit asks first, with Keep playing focused. Checked on Linux with an SDK test pad over the attract-mode fight: the picture holds still while open, B resumes, Quit exits. |
| Front end | Every main-menu mode and options screen opens and works with a controller; see Function coverage below. The orange wipe between the title and Play Now is the game's own transition, as on the console. |
| In game | Full fights to a decision in Play Now, ESPN Classic, Hard Hits and Career, one and two players. 60 fps, host render about 3 ms per frame (198 draws). Entrances and round ends run at 30 fps as the game asks (presentation interval 2). |
| Audio | The game mixes into one 6-channel buffer; the SDK mixes all six, so the ring announcer, commentary and coach (centre channel) are heard. Before that only the front pair played and every voice was silent. Mixed output recorded with `XBE_DSOUND_DUMP`; heard by hand in fights. |
| Performance | In a fight the game rewrites four 512 KB A8R8G8B8 textures in about two frames of three; uploading them costs about 0.4 ms a frame (0.9 ms before the SDK copied 32-bit texels whole). In a fight at 60 fps the whole process uses about 39% of one core (game thread 18%, render thread 17%); the host renders a frame in about 3.2 ms. Pacing at the main menu: no frame over 20 ms in 109 s. Memory flat at 195 MB over a 10-minute fight. AMD Ryzen 5 5600X, Radeon RX 6800, Linux, Vulkan. On an RTX 3060 (Linux, Vulkan), 17 frames over 20 ms in 35 s of a fight, from 72 before that change. |
| Hardware runs | Scripted Play Now fight (`PE3_PAD_SCRIPT`, headless, `XBE_PERF=1 XBE_VK_TRACE_PACING=1`), default settings, last 44 s of a 170 s run. Intel Core i7-6700K, RTX 3060 12 GB, 16 GB, Linux, Vulkan: 60.0 fps mean, 34 frames over 20 ms, worst 25 ms. Steam Deck (AMD Custom APU 0405, 16 GB, SteamOS 3.9, RADV), the Linux release package as shipped: 60.0 fps mean, 99 frames over 20 ms, worst 29 ms; host rendering stayed near 3 ms a frame and the game thread never waited, so the late frames are on the GPU or present side. No errors on either. The v0.2.0 package on the same Steam Deck at its screen's size (1280x800, a virtual gamescope display, 4x filtering), 58 s of the fight: 60.0 fps with anti-aliasing off, 2x and 4x, taking 1.9, 2.5 and 3.5 ms of GPU time a frame; 126 to 143 frames over 20 ms, worst 28 ms. Gaming Mode, played by hand on the built-in screen (v0.2.0 package added to Steam, suggested settings with 2x MSAA, 1280x800): detected as Gaming Mode, full-screen picture, the built-in controls through Steam Input, sound from the speakers, about 6 minutes with no errors and a clean exit. The frame rate was not logged in that session. |
| Release packages | Built by `.github/workflows/release.yml` from the `linux-dist` / `dist` presets: no game code; the first start builds the game module from the player's disc with the bundled LLVM 22.1.8 clang and lld. Player tests of the downloaded packages (disc in `assets/`, first start, play, quit): Ryzen 5 5600X / RX 6800, Linux, built in 53 s; Ryzen 3 PRO 2200G / Vega 8, 8 GB, Windows 11, new settings, 424 s; Steam Deck, SteamOS 3.9, no system compiler, 132 s, then the scripted fight at 60.0 fps. |
| Windows build | `build.ps1` builds the game (SDL host, Vulkan and Direct3D 12). A scripted Play Now fight holds 60 fps on both renderers with no errors, entrances at interval 2, and the settings panel saves its choice. Radeon Vega 8, 1080p borderless, Vulkan, 4x filtering, 65 s of a scripted fight: 59.9 fps with anti-aliasing off (GPU about 65%), 53.1 fps with 2x MSAA (lowest second 46.7, GPU about 98%), so the suggested settings leave it off on integrated graphics. The same fight in a 3840x2160 window at 50% render scale, anti-aliasing off: 59.9 fps, lowest second 57.0, GPU about 74% (the screen was 1080p, so no 4K display was driven). The suggestion on integrated graphics is 75% above 1200 lines and 50% above 1600. |

## Open

- **Push-buffer methods dropped (no action needed so far).** The walker drops three methods.
  `0x0208` (surface format, value 0) and `0x1D7C` (anti-aliasing control, value `0xFFFF0000`: off,
  every sample enabled) are written once at start-up. `0x1710` (break vertex buffer cache) is written
  once at start-up and then thousands of times in a fight; the Vulkan renderer copies vertices from
  game memory or compares them with its last copy on every draw, so it has no stale vertices to
  flush. No screen checked so far shows an effect of the three.
- **Deleting the active profile.** Its save is removed, but the Profile Manager keeps listing it
  as active until another profile is made active. Not yet compared with the console.
- **Unresolved XDK functions.** 68 names are 0 in `config/game.toml`. `.XTLID` shows that 30
  of them are not linked into the image, and the 4 Bink names have no section. Game code calls
  43 unnamed addresses in the D3D section, 7 in DSOUND and 8 in XGRPH directly; which of those
  the host must replace is open. The DSOUND exports running original code at boot are `B00A3`
  (`0x4677B6`), `B0067` (`0x4687E2`) and `B0080` (`0x468934`).
- **CRT math (no action needed).** `crt_sin`, `crt_cos`, `crt_tan`, `crt_atan`, `crt_sqrt`,
  `crt_log` and `crt_log10` are 0 because the image does not link them: the CRT's shared math
  helpers are called only by `acos`, `asin` and `pow`, which are bound. Game code uses inline x87
  instead (`fsin` 42, `fcos` 38, `fsqrt` 284, `fpatan` 26, `fyl2x` 27 sites), which the recompiler
  translates.
- **Unimplemented instructions (no action needed so far).** SSE2 integer instructions at
  `0x31F62F`-`0x31F655` sit on a path the console's CPU (no SSE2) cannot take. The rest are in
  data the analysis decoded as code. None has trapped in a run.

## Function coverage

Linux, Vulkan, headless, driven with `PE3_PAD_CMD` and checked frame by frame
([testing.md](testing.md)). Every item below worked; the runs (more than an hour of play) logged no
error or warning.

| Area | Checked |
| --- | --- |
| Boot and profiles | Logos, title, attract mode. Create, save, load at start, make active, delete. Settings save, load, delete. Autosave overwrite prompts. Saves survive a restart. |
| Options | Gameplay values (difficulty, rounds, round length, Display Type preset, HUD off) change, apply in fights and persist; Audio, EA Trax and Controller screens; Extras videos (`.nfx`), credits, record books. |
| Play Now | Corner, roster browsing across weight classes, ratings, three unlocked venues; full fight with corner scenes, replay, judges' scores, fight totals, rematch. |
| ESPN Classic | Nine rivalries, locked entries refuse selection; era look (black and white) in the fight. |
| In fight | Pause menu: controller select, settings (camera change applies), fight totals, rematch, throw in the towel. |
| Two players | Second controller joins at corner select, picks a boxer, controls it in the fight. |
| Career | Create Champ editor (all tabs, face sculpting morphs the head); Career Central, Fight Store, Trophy Case, contracts, trainer, training games, career fight, record and purse, Edit Boxer, save, restart, retire, Hall of Fame, Rebuild a Legend. |
| Game Modes | Hard Hits (button punching); Training: Combo Dummy, Heavy Bag, Weightlifting (partial stick pressure), Sparring lessons; Xbox Live fails cleanly ("Unable to load Gamertags") and returns to the title. |
