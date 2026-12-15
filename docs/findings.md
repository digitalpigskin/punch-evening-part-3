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
