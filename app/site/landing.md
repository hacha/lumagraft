# LUMAGRAFT

A video synthesizer you play live on the FM-1. Lumagraft is firmware for the M-VAVE FM-1. You build a picture from a
chain of small nodes and play it with the knobs and keys. The picture shows on the FM-1's screen and goes to a computer
as a USB camera. It makes no sound.

It is strongly influenced by [hydra](https://hydra.ojack.xyz), Olivia Jack's live-coding video synth, and its nodes
follow hydra's functions. The names on the screen follow the fork
[hacha/hydra-synth](https://github.com/hacha/hydra-synth). You write no code: keys put nodes in, and knobs turn them.

![The FM-1 screen while playing: a kaleidoscope of blue and orange waves above the chain osc, kaleid, noi, mod and three knobs of kaleid](manual/img/screen-playing.png "Lumagraft on the FM-1's screen")

This is version {{VERSION}}. You install it at your own risk.

> **Flashing light:** Lumagraft can make pictures that flash fast. This can affect people with photosensitive
> epilepsy. Warn your audience and use it with care. This applies in the browser too.
> [More in the manual](manual/#s7).

- [Try it in the browser](emu/). The screen and the panel run here, so you don't need an FM-1.
- [Install](install/) it from Chrome or Edge, with the FM-1 connected by USB.
- The [Manual](manual/) explains the screen, the controls, the nodes and saving.
- [Download {{PKG}}](firmware/{{PKG}}) to install from the command line. In a copy of the source with its submodules,
  run `python3 base/tools/fm1_install.py {{PKG}}` with the file's path. It needs mido and python-rtmidi.
- The [Source](https://github.com/hacha/lumagraft) is under GPL-3.0-only.

## What you can do

- Build chains of up to 24 nodes, from 41 kinds: sources, geometry, color, blend and modulate.
- Mix four buffers, and feed a picture back into itself.
- Move knobs with lists of steps, an LFO and trigger keys.
- Play effects such as strobe, freeze and glitch.
- Tap the tempo, or take it from a MIDI clock.
- Keep patches in four slots.

## Before you install

**Slots share flash memory.** Another firmware may keep data where Lumagraft keeps its slots. Saving in one can
overwrite the other's data. Lumagraft cannot back up its slots yet. See [Slots](manual/#s14) in the manual.

**Going back to the stock firmware:** the [installer](install/) puts it back on, from the file you download from
M-VAVE. It has not been tried yet on an FM-1 with Lumagraft. See [Troubleshooting](manual/#s15) in the manual.

## Credits

- Built on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0) and felucca-bsp, which come from Felucca by
  Leo Kuroshita (Hügelton Instruments).
- The nodes follow the functions of [hydra](https://github.com/hydra-synth/hydra) by Olivia Jack and its contributors,
  and of the fork [hacha/hydra-synth](https://github.com/hacha/hydra-synth). Their code is not used.
- Started from fm1-base's template by Charles Vestal. Files taken from that template keep their MPL-2.0 notices.
- The JPEG encoder and the USB camera are from
  [Synthesthetic](https://github.com/michaeljsmalley/synthesthetic) (GPL-3.0-only).

M-VAVE and FM-1 are trademarks of their owners. Lumagraft is not affiliated with M-VAVE.
