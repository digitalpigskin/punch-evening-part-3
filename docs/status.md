# Status

## Supported image

`default.xbe` (USA, title `45410086`), SHA-1 `347d3fbfbedcc4ecc25608c82add05b48037b0ef`. Every
XDK library in the image is build 5849, so `config/game.toml` uses `xdk = 5849`.

## Bring-up

| Step | State |
| --- | --- |
| XDK symbols | 172 of 240 functions, 12 of 12 data found by `xbe_symbols`; `_setjmp3` and `longjmp` named by hand. |
| Recompile | 41,648 functions, 498 jump tables, 3 setjmp continuations. Builds on Linux. |
| Boot | Kernel, file system (disc image), D3D device on Vulkan, DirectSound. Loading screen draws and presents. |
| Front end | Assets and shaders load; the game runs at 60 fps but draws nothing after the loading screen (see Open). |
| In game | Not reached. |
| Audio | DirectSound buffers created and mixed; 177 voices. |
| Windows build | Host tools only. |

## Open

- **Front end draws nothing.** From about two seconds the engine writes NV2A methods straight
  into the push buffer, and the host's push-buffer walker drops the ones it does not translate:
  register-combiner state (`0x260`-`0x27C`, `0xAA0`-`0xADC`, `0x1E40`-`0x1E60`, `0x288`/`0x28C`)
  and inline-array draws (`0x1818`). Whether this is the whole cause is not yet confirmed.
- **Unresolved XDK functions.** 68 names are 0 in `config/game.toml`. `.XTLID` shows that 30
  of them are not linked into the image, and the 4 Bink names have no section. Game code calls
  43 unnamed addresses in the D3D section, 7 in DSOUND and 8 in XGRPH directly; which of those
  the host must replace is open. The DSOUND exports running original code at boot are `B00A3`
  (`0x4677B6`), `B0067` (`0x4687E2`) and `B0080` (`0x468934`).
- **CRT math.** `crt_sin`, `crt_cos`, `crt_tan`, `crt_atan`, `crt_sqrt`, `crt_log` and
  `crt_log10` are unresolved, so the game's x87 math runs recompiled (see the SDK's
  `runtime/xdk/crt_math.cpp` for why that is unreliable).
