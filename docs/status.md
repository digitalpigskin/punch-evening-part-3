# Status

## Supported image

`default.xbe` (USA, title `45410086`), SHA-1 `347d3fbfbedcc4ecc25608c82add05b48037b0ef`. Every
XDK library in the image is build 5849, so `config/game.toml` uses `xdk = 5849`.

## Bring-up

| Step | State |
| --- | --- |
| XDK symbols | 172 of 240 functions, 12 of 12 data found by `xbe_symbols`; `_setjmp3`, `longjmp`, `D3DDevice_BeginPush` and `D3DDevice_EndPush` named by hand. |
| Recompile | 41,648 functions, 498 jump tables, 3 setjmp continuations. Builds on Linux. |
| Boot | Kernel, file system (disc image), D3D device on Vulkan, DirectSound. Loading screen draws and presents. |
| Front end | Logo, title and attract-mode fights render at 60 fps (headless, Vulkan). Menus and input not yet checked. |
| In game | Attract-mode fights render (boxers, ring, arena, crowd). Playable fights not yet reached. |
| Audio | DirectSound buffers created and mixed; 177 voices. |
| Windows build | Host tools only. |

## Open

- **Push-buffer methods still dropped.** With BeginPush/EndPush decoded, the walker drops four
  methods, each written once at start-up: `0x0208`, `0x1710`, `0x1B20` and `0x1D7C`. Their
  effect is not yet known.
- **Unresolved XDK functions.** 68 names are 0 in `config/game.toml`. `.XTLID` shows that 30
  of them are not linked into the image, and the 4 Bink names have no section. Game code calls
  43 unnamed addresses in the D3D section, 7 in DSOUND and 8 in XGRPH directly; which of those
  the host must replace is open. The DSOUND exports running original code at boot are `B00A3`
  (`0x4677B6`), `B0067` (`0x4687E2`) and `B0080` (`0x468934`).
- **CRT math.** `crt_sin`, `crt_cos`, `crt_tan`, `crt_atan`, `crt_sqrt`, `crt_log` and
  `crt_log10` are unresolved, so the game's x87 math runs recompiled (see the SDK's
  `runtime/xdk/crt_math.cpp` for why that is unreliable).
