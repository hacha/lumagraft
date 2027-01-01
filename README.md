# Lumagraft

Lumagraft is a video synthesizer for the M-VAVE FM-1. You build a picture live from a chain of small nodes and play it
with the knobs and keys. The picture goes to a computer as a USB camera. Lumagraft makes no sound.

It is strongly influenced by [hydra](https://hydra.ojack.xyz), the live-coding video synth, and its nodes follow hydra's
functions. See [Influences](#influences).

**Version 1.0.1.** You install it at your own risk.

![The FM-1 screen while playing: a kaleidoscope of blue and orange waves above the chain osc, kaleid, noi, mod and three knobs of kaleid](app/docs/img/screen-playing.png)

- [Manual](app/docs/MANUAL.md)
- [日本語マニュアル](app/docs/MANUAL.ja.md) (Japanese manual)

## Get it

- The web page, with the manual and an emulator to try it in the browser (no FM-1 needed):
  https://hacha.github.io/lumagraft/
- Install: connect the FM-1 by USB, open the install page, https://hacha.github.io/lumagraft/install/, in Chrome or
  Edge, press Install and allow MIDI when the browser asks. It writes the package for you.
- Download: the package (`lumagraft-X.Y.fwsc`) is on [GitHub Releases](https://github.com/hacha/lumagraft/releases).
  It is built there from this source, and signed with build provenance so that you can check it. To install it from
  the command line, in a clone with its submodules, run `python3 base/tools/fm1_install.py lumagraft-X.Y.fwsc` (needs
  Python with mido and python-rtmidi).
- To build it yourself, see [Build and install](#build-and-install).

## What it can do

- Chains of up to 24 nodes, with 41 kinds of node in five groups.
- Four buffers, o0 to o3. A chain can use another buffer's picture, or its own last frame for feedback.
- A list of steps (SEQ) and an LFO on any knob.
- Three trigger keys, OP1 to OP3, that move the knobs you give them. You play them on the ENV and FX pages.
- Effects on the black keys of the FX page, such as strobe, freeze and glitch.
- Tempo tapped with PLAY, or taken from a MIDI clock on USB or the TRS jack.
- Four slots that each keep a whole patch.

## First steps

These steps start from power-on with empty slots. If a slot holds a patch, the FM-1 starts with that patch instead.

1. Turn the FM-1 on. The focus is on `osc`, the first node of the chain `osc noi mod`.
2. Connect the FM-1 to a computer with USB. In an app that uses a webcam, choose the camera **Lumagraft FM-1**.
3. Turn K1 to change the stripes.
4. Turn SELECT to the right to move the focus to `noi`, then `mod`. On `mod`, turn K1 to change the bending.
5. Turn SELECT all the way to the left, back to `osc`.
6. Press the 2nd black key (GEOMETRY), then the 6th white key. A `kaleid` node goes in after `osc`. Turn K1 to change
   its number of sides.

## The nodes

By group, with the names the screen shows:

- SOURCE: osc, noi, noi1, vor, sha, grad, sol, o0, o1, o2, o3
- GEOMETRY: rot, sca, pix, rep, mrep, kaleid, scr, mirror
- COLOR: bri, cont, sat, hue, col, colama, pstr, thr, inv, lu, shift
- BLEND: ble, lay, add, sub, mul, diff, screen, mask
- MODULATE: mod, modRot, modSca

## Influences

Lumagraft is strongly influenced by [hydra](https://github.com/hydra-synth/hydra), Olivia Jack's video synth for live
coding in the browser. As in hydra, a picture starts from a source and goes through a chain of small functions, and other
pictures blend into it or bend it. The nodes follow hydra's functions: their names, their arguments and what they do. The
buffers o0 to o3, feedback from a buffer's own last frame, and lists of values with fast, smooth, ease and offset follow
hydra too.

It is not a port. The code is written for the FM-1, in C, and hydra's code is not in it.

The names follow [hacha/hydra-synth](https://github.com/hacha/hydra-synth), a fork of hydra's engine
[hydra-synth](https://github.com/hydra-synth/hydra-synth) with shorter names and more functions for live coding. These
follow the fork:

- the short names on the screen, such as `noi` for noise, `lay` for layer and `modRot` for modulateRotate
- the nodes `noi1`, `mirror`, `mrep` and `screen`, the smoothness and amount of `kaleid`, and the amount of `diff`

So if you know hydra, you can read a chain. This line in the fork

```js
osc(60).rot(0.5).mod(noi(3), 0.2).out(o0)
```

is the chain `osc rot noi mod` in buffer o0. A branch (`noi` here) comes just before the node that takes it.

What is different:

- You write no code. Keys put nodes in, and knobs turn their arguments.
- Not all of hydra's functions are here.
- The picture is not stretched to a square: a circle stays round, and a turn keeps its shape.

## Before you use it

**Flashing light.** Lumagraft can make pictures that flash fast. This can affect people with photosensitive epilepsy.
Warn your audience and use it with care. Take care with the STROBE effect, and with anything that changes the brightness
fast: a fast SEQ list, a SQUARE or RANDOM LFO, fast trigger keys, or `inv` in feedback.

**Flash memory.** The slots are in the FM-1's flash at 0xB7000..0xCFFFF. Another firmware may keep data of its own
there. A save in Lumagraft can overwrite it, and the other firmware can overwrite your slots. Lumagraft cannot back up
its slots yet.

**Your own risk.** You install Lumagraft at your own risk. To go back to the stock firmware, use "Back to the stock
firmware" on the install page, with the file you download from M-VAVE. This has not been tried yet on an FM-1 with
Lumagraft. The last resort is a rescue script; it has not been tried with Lumagraft either. See
"15. Troubleshooting" in the [manual](app/docs/MANUAL.md).

## Build and install

This is for building from the source. `./install.sh` builds, then installs over USB.

To build for the FM-1 you need:

- The JieLi Linux toolchain (default `~/.jieli/toolchain`, or set `JIELI_TOOLCHAIN`)
- The AC79 SDK (default `~/fw-AC79_AIoT_SDK`, or set `AC79_SDK`)
- Python with Pillow, for every build (set `PYTHON` to choose which Python)
- Docker on macOS, to run the toolchain

To install, that Python also needs mido and python-rtmidi. The browser version needs Emscripten in your PATH.

Before you install over an earlier Lumagraft, save your work to a slot. The FM-1 restarts, and unsaved work is lost.
Do not unplug the cable while it writes.

Run these in the repository's folder:

```sh
git submodule update --init --recursive
./build.sh --host                     # host simulator (needs a C compiler)
./test.sh                             # the host simulator, every script in app/tests
./build.sh --web                      # browser emulator (Emscripten)
./serve.sh                            # the emulator on http://localhost:8000/
./build.sh                            # device package (JieLi toolchain + AC79 SDK)
./install.sh                          # build it and install it on an FM-1 over USB (--no-build: the last build)
./install.sh --info                   # the connected FM-1's identity only
./site.sh --preview                   # the site's front pages and manuals, in app/build/site
```

## Licence and credits

Lumagraft is GPL-3.0-only (see [LICENSE](LICENSE)). [LICENSING.md](LICENSING.md) says what is under which licence.

- It is built on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0) and felucca-bsp, which come from
  Felucca by Leo Kuroshita (Hügelton Instruments).
- Its nodes follow the functions of [hydra](https://github.com/hydra-synth/hydra) by Olivia Jack and its contributors, and
  of the fork [hacha/hydra-synth](https://github.com/hacha/hydra-synth). Their code is not used here.
- It started from fm1-base's template by Charles Vestal.
- The JPEG encoder and the USB camera are from
  [Synthesthetic](https://github.com/michaeljsmalley/synthesthetic) (GPL-3.0-only).

M-VAVE and FM-1 are trademarks of their owners. Lumagraft is not affiliated with M-VAVE.
