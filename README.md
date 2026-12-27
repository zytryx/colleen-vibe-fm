# COLLEEN for the VIBE FM

An 8-bit Atari's POKEY sound chip as a four-track groovebox, a synth and a player for `.sap` tunes. It is a port of COLLEEN for the
M-VAVE FM-1; the sound engine gives the same numbers as the original at the FM-1's sample rate.

![The sequencer page](screenshot.png)

Tested by scripts in the SDK's simulator, not yet on a VIBE FM.

## Install

- Plugin: drop `dist/colleen.zip` on the VIBE FM window.
- Browser: open `dist/colleen.wasm` at https://play.thefirmwarehub.com/

## Controls

HOME shows what every control does on the page you are on.

| Control | Sound pages | SEQ | TUNE |
|---|---|---|---|
| K1-K6, MENU | page; again: its next tab | K6 | MENU |
| 1-4 | the four values shown | the same | the same |
| A | track | step | channel |
| B | sound (36) | note | tune |
| DATA | pattern | pattern | song; in FILES: row |
| F1-F6 | mute 1-4, solo, 16-step loudness | rest, tie, mute, clear, copy, paste | channels 1-4, wide, start / clear |
| Pads | notes in the scale, or drums | steps on / off | notes |
| PLAY / STOP / REC | groovebox | groovebox | tune |

Nothing sounds until a key or PLAY is pressed, unless a DAW is playing: then the patterns follow it. The settings, the patterns and
the chosen tune are kept.

Tunes come from the folders, cards and sticks the host offers (TUNE, FILES), or are dropped on the window. Up to 96 KB each.

## Build

On Linux, or in WSL on Windows (x86-64):

    bash tools/get_vibe.sh        (once: the SDK, Zig, Node)
    bash tools/build_vibe.sh
    python tests/run.py           (needs numpy and Pillow)

`tests/same.c` and `tests/compare.py` compared the engine with the FM-1 version, whose source is not here.

## Files

In `colleen/`: `sound.h` audio flow · `main.c` controls, storage · `params.h` settings, DAW parameters · `grid.h` patterns ·
`files.h` tunes · `screens.h`, `look.h` screens · `pokey.c`, `synth.c`, `chan.c`, `fx.c`, `player.c`, `sap.c` the engine.

## Licence

GPL-3.0-or-later (`LICENSE`), except these parts, whose texts are in `LICENSES/`:

- `colleen/cpu/cpu6510.h`: BSD-2-Clause, from FM-1 SID by Joakim Eriksson
- `colleen/fastmath.h`: MPL-2.0, Copyright (C) 2026 Charles Vestal, from fm1-base
- the VIBE FM SDK, built into the files in `dist/`: Apache-2.0, Copyright 2026 Sven Trogus, with fonts under the OFL 1.1

Built with the VIBE FM SDK. "VIBE FM" is a trademark of Sven Trogus. Not connected with Atari; the start screen's symbol resembles
Atari's trademark.
