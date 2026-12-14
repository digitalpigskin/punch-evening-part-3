# Status

## Supported image

`default.xbe` (USA, title `45410086`), SHA-1 `347d3fbfbedcc4ecc25608c82add05b48037b0ef`. Every
XDK library in the image is build 5849, so `config/game.toml` uses `xdk = 5849`.

## Bring-up

| Step | State |
| --- | --- |
| XDK symbols | 172 of 240 functions, 12 of 12 data found by `xbe_symbols`. |
| Recompile | Not started. |
| Boot to first frame | Not started. |
| Front end | Not started. |
| In game | Not started. |
| Audio | Not started. |
| Windows build | Host tools only. |

## Open

- **Unresolved XDK functions (68).** These are 0 in `config/game.toml` and trap if called. Most are
  DirectSound buffer and stream setters, plus some Direct3D (`BeginPush`/`EndPush`, lights and
  materials, `SetPalette`, `SwitchTexture`), Bink, CRT math and `getsockopt`. Find the ones the
  game calls and fill them in by hand, or extend the 5849 signature set in the SDK.
- `IDirectSoundBuffer_SetFilter` matched two addresses (`0x4687E2`, `0x4687FE`); confirm which
  one is right.
