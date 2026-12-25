# Findings

How each fix works and the evidence behind it. One section per fix: what was observed, the cause,
the change, and how it was verified. Write in prose with addresses; no decompiler output.

## setjmp/longjmp in D3DX's texture loader

**Observed.** About one second after boot, an indirect call to `0x44CB52` trapped with "no
recompiled function".

**Cause.** `0x44CB52` is the return address of a call to `_setjmp3` (`0x328640`). D3DX tries
libjpeg on the texture files it loads, and libjpeg's error exit (`0x44C30E`) calls `longjmp`
(`0x3285C4`) for a file that is not a JPEG (the file opened just before the trap is a `.tga`).
The jump lands in the
middle of a recompiled function. The libjpeg source-manager callback at `0x44C32A` is reached only
through a pointer and was also missing from the analysis.

**Change.** `_setjmp3` and `longjmp` are named in `config/game.toml`, and `0x44C32A` is an extra
entry. The SDK turns each `_setjmp3` return address into a continuation, and its `longjmp`
resumes there.

**Verified.** The recompiler reports three setjmp call sites. A headless run now loads for
60 seconds with no trap.

## BeginPush and EndPush

**Observed.** After the loading screen the game ran its frame loop at 60 fps but the host saw
no draws, and every captured frame was black.

**Cause.** The engine draws almost everything through `D3DDevice_BeginPush`/`EndPush` ranges,
which the 5849 signature set cannot find. Traced over a 20-second run, `0x43B4D0` and
`0x43B4F0` were each called about 70 times a second. `0x43B4D0` flushes lazy state, adds one
to the dword count and tail-jumps to the push-space helper at `0x43B9A0`, which is BeginPush.
`0x43B4F0` stores its argument as the device's push pointer, which is EndPush. Unnamed, both ran
recompiled, and the host never decoded the ranges.

**Change.** Both are named in `config/game.toml`, so the SDK's BeginPush/EndPush replacements
decode each range into draws.

**Verified.** Frames captured every 300 presents show the logo, the title screen and
attract-mode fights. Before the change, the same captures were a single colour.

## The knockdown count was black

**Observed.** While the player's boxer was down, the screen was black except for the count. On a Radeon
Vega 8 with Vulkan the scene also ran at about 23 fps where the game asks for 30.

**Cause.** Three SDK faults, found with `CAPTURE` (`PE3_PAD_CMD`) during the count:

- The game draws the referee, copies the frame to a 512x512 texture and draws it twice with blend
  factors `0x8003`/`0x8004` (constant alpha) and blend colour `4C000000`. Both renderers used the
  colour, which is 0, instead of the alpha.
- The effect at `0x1111D0`-`0x11127C` saves the current vertex shader handle, sets its own and
  restores it. The SDK kept the handle at device `+0x380`, but XDK 5849 has it at `+0x798`, so 0 was
  restored and the next five inline draws (the ring around the count, the L and R markers and their
  rings) were dropped for having no vertex size.
- The scene reads two targets back a frame. The Vulkan buffers were in uncached memory, which the CPU
  reads slowly.

**Change.** All three are fixed in the SDK.

**Verified.** Linux, Vulkan, Radeon RX 6800: the count shows the referee in double vision, the count in
its ring and both stick markers, at the 30 fps the game asks for. The read-back wait falls from 8.1 ms
to 2.1 ms a frame.
Windows, Radeon Vega 8, Vulkan and Direct3D 12: the same picture. Vulkan rises from about 23.5 to
30 fps, with the read-back wait down from 35.8 ms to 20.5 ms a frame; Direct3D 12 stays at 30 fps with
a wait of about 22 ms.

**Open.** Two small blur targets (128x128 and 64x64) stay black. The game gives those draws a
perspective matrix instead of the 2D one, so nothing lands in them. Not yet compared with the console.

## P8 textures need `D3DDevice_SetPalette` bound

The fight HUD (health and stamina meters and their frames) is drawn from a 256x256 P8 atlas. The 5849
signature set had no `D3DDevice_SetPalette` record, so the game's own copy at `0x435BD0` ran. It
stores the palette at device `+0xF98` and pushes NV2A method `0x1B20 + stage * 0x40`, but the HLE
state the renderer reads never received it. The atlas was then decoded without a palette, and the
raw indices showed as greys: white bar blocks with speckle, and stippled frames.

`D3DDevice_SetPalette = 0x435BD0` in `config/game.toml` fixes it. The SDK's 5849 set gained the same
record (identical to 5558's), so the matcher now finds it on its own.

Seen by dumping the atlas with `XBE_VK_DUMP_TEX=1 XBE_DUMP_TEX_ADDR=0x8345C180` (logged `pal=00000000`)
after `XBE_VK_DEBUG_PRESENT` named it as the texture of every HUD quad.

## Speech is on the centre channel of a 6-channel buffer

The game mixes its own audio into one looping 6-channel PCM buffer (mix bins 0-5). The ring
announcer, commentary and coach are on channel 2, the centre; music is on the front pair. The SDK's
mixer used to read only channels 0 and 1 of a voice, so every voice was silent while the music
played. A per-channel level trace showed the centre carrying -14 to -20 dB of speech, starting just
after each read of `comdat.big`, `radat.big` or `trndat.big`. The SDK mixes every channel, each pair
on its own run of mix bins, folded to stereo.

## Entrances run at presentation interval 2

For the pre-fight entrances and the end of each round the game stores
`D3DRS_PRESENTATIONINTERVAL = 2` in the library's render-state table (inline, as a deferred state),
so the console shows them at 30 fps. The SDK used to pace every swap at 60, which played them at
double speed (the entrances took 28 s instead of 56 s). The SDK reads the interval at each swap and
holds the frame for that many vblanks; the log notes each change
(`d3d: presentation interval N at present P`).

## Four textures are rewritten from the CPU during a fight

In a fight the game rewrites four swizzled A8R8G8B8 textures (two 512x256, two 256x512, 512 KB
each) in about two frames of three, locking each one before it writes. A full hash at each upload
showed that every re-upload is a real change, so they cannot be skipped. Converting them texel by
texel was most of the upload cost; the SDK copies 32-bit texels whole (byte-identical output), which
halved upload time on the Radeon and cut frames over 20 ms on the RTX 3060 from 72 to 17 in 35 s.

## The fight clock

A float at `0x596668` holds the seconds of the fight scene. It starts at the fight's intro, rises by
one a second while the fight is played, stands still while the pause menu is up, and stays put on
the menus. Found by comparing memory snapshots taken every 120 presents through a scripted Play Now
fight paused and resumed twice; two runs gave the same address and the same behaviour. An earlier
in-game settings panel read it once a UI frame, to open on a thumbstick click only while the clock
stood still; the panel has since given way to the startup menu. A pad hook can't sample it
itself, because the game reads the controller only now and then on the pause screen.

Also seen, not used: while a fight is played the word at `0x564f18` points to `0x565128`, and on the
menus and the pause screen it points into the heap.


## Help opens while Y is held

**Observed.** The main menu offers Y HELP, but after a press of Y (0.15 s and 0.40 s) the screen was
still the plain main menu (issue #2).

**Cause.** The game works this way; the check looked too late. `GUI/overlay.viv` and
`GUI/custom.viv` hold the menu scripts the game loads (`FEAPT` holds a second set, which the
executable's screen names do not match). Y is key code 305 there, both `SQUARE` and `HELP`. The
main menu passes it to the default handler, which opens `controls/hlpPopup`, and that popup closes
itself on the button's release (`HELP_RELEASE`, 1305). The main menu and Game Modes each set
the popup's text when they open.

**Verified.** The v0.2.0 Linux package with `PE3_PAD_CMD`, a frame saved with `CAPTURE` at each
step: 2 s and 3.5 s into `Y 6` the Help panel is up ("Select/Continue", "Highlight item"); after the
release it is gone, and 3 s after a `Y 0.4` there is nothing to see, as in the first check.

## Menu text is handed over when a screen is built

`0x262D33` receives each string a menu screen shows, as UTF-16 (second stack argument), once when
the screen is built: titles, items, the button legend ("SELECT", "HELP", "BACK"), the music ticker.
The text is not handed over again per frame, so a hook there sees screens change, not draws. The
main menu is the only screen that sends "PLAY NOW", which makes it a main-menu marker: it is
cleared by the next screen's text ("LOADING", "SELECT CORNER"). The fight's pause menu and its
quit dialog send nothing here. The main menu's screen arrives in one burst within about a
millisecond: on the first visit its items come last, but coming back from a fight (Throw in the
Towel, then B twice) its title art's words follow the items, so text that close behind a main
menu item doesn't clear the marker; moving the cursor sends "PLAY NOW" again. Found by
hooking every function that reads 16-bit characters and logging the ones handed "PLAY NOW",
"SELECT" or "HELP" on the way to the main menu; this was the only one that sees every screen's
text. The quit combo (`src/common/quit_combo.cpp`) uses it.
