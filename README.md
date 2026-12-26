# Lumagraft

A generative video synthesizer for the M-VAVE FM-1. It sends its picture to a computer as a USB camera (UVC).

Status: a second prototype. A picture is a chain of small nodes: a source, then nodes that move it, colour it, or blend
it and bend it with a branch (a source of its own). Four buffers, o0..o3, each a chain of up to 24 nodes, and any chain
can use any buffer's picture as a source. A whole patch is kept in one of four slots. There is no sound yet.

## Playing it

| Control | What it does |
|---|---|
| SELECT | moves the focus along the chain. With SEL held: moves the focused node (a blend or modulate node with its branch). One past the last node is an empty place, "+" |
| Black keys 1..5 | choose a group: SOURCE, GEOMETRY, COLOR, BLEND, MODULATE. It stays chosen |
| White keys | put the group's node in after the focus at once. A source replaces the source of the focused picture; a blend or modulate node brings a branch |
| ALGORITHM | another kind for the focused node: OCT+ takes it, OCT- or SELECT leaves it as it was. At "+": picks a new node to add there |
| OCT+ | an empty place, "+", after the focus. There ALGORITHM picks a new node (OCT+ takes it, OCT- closes the place) and a white key puts its kind in at once. Held while ALGORITHM turns: let go, it is taken |
| OCT- | takes the focused node out (a branch's source or the node that takes it: the whole branch) |
| K1..K4 | the focused node's knobs: a click moves the last figure shown by one, wherever the value is; turned faster, further |
| SEQ | the knob touched last as a list of up to 16 values: hold a white key (a step) and turn a knob. With no key held, K1..K4: fast, smooth, ease, offset. OCT+ / OCT-: a step more / less. ALGORITHM: another knob |
| LFO | the same knob's LFO, on top of its list: FORM, RATE, and the two values it goes between, FROM and TO (the knob moves both). With SEL held, FROM or TO sets both evenly around the knob. ALGORITHM: another knob |
| HOME | back to the node's knobs |
| ENV | the focused node off and on (not a source) |
| FX | a page of effects on what goes out to the camera, whatever chain it is (the screen shows that picture meanwhile); FX again or HOME goes back. Black keys, from the left: BLACK, STROBE, (free), FREEZE, REVERSE, RUSH, SMEAR, SHAKE, MIRROR, MOSAIC, GLITCH. On while held, several at once; two quick presses keep one on until it is pressed again (not BLACK or STROBE). K1: the amount of the one pressed last; SELECT: K1 for another, without playing it. STROBE flashes fast: warn viewers who may be photosensitive |
| EDIT | undo, each buffer its own: the chain goes back, the knobs stay as they are. After a load: back to the patch before it, until something is changed |
| PLAY | tapped in time: the tempo. One tap: the beat starts here. Held: SELECT turns the tempo by 0.1, ALGORITHM by 1 |
| GLO | the four slots for a whole patch (the four chains, the buffer sent out, the tempo): SELECT or white keys 1..4 choose, OCT+ loads, OCT- twice deletes (any other button in between: no), HOME closes. Under them NEW (or white key 5): OCT+ starts over from the first chains, in no slot. A load and NEW leave the tempo as it is, and EDIT right after goes back; the FM-1 starts with the slot used last, and its tempo. GLO again shows a second page, what goes over the picture on the FM-1's screen (never the camera's): FPS and LOAD, both off at first, chosen with SELECT or white keys 1 and 2, switched with OCT+ and kept over power-off (not part of a patch); GLO once more goes back to the slots |
| SAVE | opens the same page; SAVE again saves to the chosen slot (at first the one in use) |
| PRESETS | the buffer worked on |
| REC | sends that buffer out to the camera |
| ARP | nothing yet (it says so) |
| MASTER | nothing yet |

At power-on the FM-1's screen (not the camera) shows a 1.5 s animation of the name; touching anything but MASTER ends it
at once, and still does what it always does.

The nodes, by group, as the screen names them:

- SOURCE: osc, noi, noi1, vor, sha, grad, sol, o0, o1, o2, o3
- GEOMETRY: rot, sca, pix, rep, mrep, kaleid, scr, mirror
- COLOR: bri, cont, sat, hue, col, colama, pstr, thr, inv, lu, shift
- BLEND: ble, lay, add, sub, mul, diff, screen, mask
- MODULATE: mod, modRot, modSca

The slots are in the flash at 0xB7000..0xCFFFF. Another firmware may keep data of its own there: a save here can
overwrite it, and it can overwrite the slots. Lumagraft cannot back its slots up yet.

## Build

```sh
git submodule update --init --recursive
./build.sh --host                     # host simulator (a C compiler is enough)
./test.sh                             # the host simulator, every script in app/tests
./build.sh --web                      # browser emulator (Emscripten)
./serve.sh                            # the emulator on http://localhost:8000/
./build.sh                            # device package (JieLi toolchain + AC79 SDK)
./install.sh                          # build it and install it on an FM-1 over USB (--no-build: the last build)
./install.sh --info                   # the connected FM-1's identity only
```

## Licence

GPL-3.0-only (see LICENSE). Built on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0) and
felucca-bsp. Files taken from fm1-base's template keep their MPL-2.0 notices. The JPEG encoder (app/engine/vjpeg.c) is
from [Synthesthetic](https://github.com/michaeljsmalley/synthesthetic) (GPL-3.0-only).
