# Lumagraft

A generative video synthesizer for the M-VAVE FM-1. It sends its picture to a computer as a USB camera (UVC).

Status: a second prototype. A picture is a chain of small nodes: a source, then nodes that move it, colour it, or blend
it and bend it with a branch (a source of its own). Four buffers, o0..o3, each a chain of up to 24 nodes, and any chain
can use any buffer's picture as a source. A whole patch is kept in one of four slots. There is no sound yet.

## Playing it

| Control | What it does |
|---|---|
| SELECT | moves the focus along the chain. With SEL held: moves the focused node (a blend or modulate node with its branch). One past the last node is an empty place, "+". On the FX and slot pages: chooses, as ALGORITHM does |
| Black keys 1..5 | choose a group: SOURCE, GEOMETRY, COLOR, BLEND, MODULATE. It stays chosen. On the ENV and FX pages the first three are the keys OP1, OP2, OP3 |
| White keys | put the group's node in after the focus at once. A source replaces the source of the focused picture; a blend or modulate node brings a branch |
| ALGORITHM | another kind for the focused node: OCT+ takes it, OCT- or SELECT leaves it as it was. At "+": picks a new node to add there. On the SEQ, LFO and ENV pages: another knob (on ENV, after the last one: on/off, the node itself). On the FX and slot pages: chooses among what is listed |
| OCT+ | an empty place, "+", after the focus. There ALGORITHM picks a new node (OCT+ takes it, OCT- closes the place) and a white key puts its kind in at once. Held while ALGORITHM turns: let go, it is taken |
| OCT- | takes the focused node out (a branch's source or the node that takes it: the whole branch) |
| K1..K4 | the focused node's knobs: a click moves the last figure shown by one, wherever the value is; turned faster, further |
| SEQ | the knob touched last as a list of up to 16 values: hold a white key (a step) and turn a knob. With no key held, K1..K4: fast, smooth, ease, offset. OCT+ / OCT-: a step more / less. ALGORITHM: another knob |
| LFO | the same knob's LFO, on top of its list: FORM, RATE, and the two values it goes between, FROM and TO (the knob moves both). With SEL held, FROM or TO sets both evenly around the knob. ALGORITHM: another knob |
| HOME | back to the node's knobs |
| ENV | the free keys OP1, OP2, OP3 (the first three black keys): a page for the knob touched last. Press one there to give it to that knob (K1: KEY, chooses without playing). While the key is held the knob is at TO (K4), there at once; let go, it comes back in DECAY (K2, 0 to 4 s, each knob its own). TO is kept as a distance from the knob, so turning the knob moves it too; lists and LFOs go on under it. A knob has one key, a key any number of knobs, in any buffer. After the last knob (ALGORITHM): on/off, the node itself, on only while the key is held (TO OFF: off while held; no DECAY). OCT- takes the key off |
| FX | a page to play, on while a black key is held, several at once. From the left: OP1, OP2, OP3 (the screen lists what the one pressed last moves), then effects on what goes out to the camera, whatever chain it is (the screen shows that picture meanwhile): BLACK, STROBE (white or black), FREEZE (at once, or slower and slower: STOP IN, 0 to 4 s), REVERSE, RUSH, ROLL (beat repeat), STUTTER, GLITCH. K1, K2: the knobs of the effect pressed last (none for OP1..OP3); ALGORITHM or SELECT: of another, without playing it. FX again or HOME goes back. STROBE flashes fast: warn viewers who may be photosensitive |
| EDIT | undo, each buffer its own: the chain goes back, the knobs stay as they are. After a load: back to the patch before it, until something is changed |
| PLAY | tapped in time: the tempo. One tap: the beat starts here. Held: SELECT turns the tempo by 0.1, ALGORITHM by 1. A MIDI clock from USB or the TRS jack is followed by itself (small MIDI in front of the tempo): the tempo and the beat are its own, and a tap only says where the beat starts |
| GLO | the four slots for a whole patch (the four chains, the buffer sent out, the tempo, and OP1, OP2, OP3 with their TO and DECAY): ALGORITHM, SELECT or white keys 1..4 choose, OCT+ loads, OCT- twice deletes (any other button in between: no), HOME closes. Under them NEW (or white key 5): OCT+ starts over from the first chains, in no slot; so it does on an empty slot. A load and NEW leave the tempo as it is, and EDIT right after goes back; the FM-1 starts with the slot used last, and its tempo. GLO again shows a second page: FPS and LOAD, what goes over the picture on the FM-1's screen (never the camera's), both off at first, on K1 and K2, and MASTER on K4, off at first (on: the MASTER knob sets the brightness of what goes out). Right: on, left: off; kept over power-off (not part of a patch); GLO once more goes back to the slots |
| SAVE | opens the same page; SAVE again saves to the chosen slot (at first the one in use) |
| PRESETS | the buffer worked on |
| REC | sends that buffer out to the camera |
| ARP | tapped: the focused node off, or on again (not a source; one that takes a branch: the whole branch with it). Held longer than 0.4 s: the other way only while it is held. On the home, LFO, SEQ and ENV pages |
| MASTER | nothing at first. Switched on (GLO's second page, K4): the brightness of what goes out, effects and all: as it is at the right end, black at the left. It is the camera's picture and, while the FM-1's screen shows the buffer sent out, that one; another buffer on the screen stays bright. Not part of a patch |

At power-on the FM-1's screen (not the camera) shows a 1.6 s animation of the name; touching anything but MASTER ends it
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
