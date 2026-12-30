# LUMAGRAFT

Lumagraft is firmware that turns the M-VAVE FM-1 into a video synthesizer. You connect small parts one at a time to build a picture on the spot, and you play it with the knobs. The picture shows on the FM-1 screen, and it also goes to a computer as a USB camera. It makes no sound.

![Lumagraft in play. Under a picture of blue and amber waves folded like a kaleidoscope are the header (o0, kaleid, 120.0), the chain osc, kaleid, noi, mod with a faint + at the end, the line of hints, and the knobs nSides 4, smoothness 0.00, amount 1.00. kaleid is filled with amber, and there is a line under noi and mod](img/screen-playing.png "Folding waves with a kaleidoscope")

---

## Contents

1. How it works
2. Install
3. Connect it to a computer
4. The screen
5. Controls and lights
6. Build a chain
7. The nodes
8. SEQ
9. LFO
10. Trigger keys OP1 to OP3 (ENV)
11. Buffers and feedback
12. Tempo
13. Effects (FX)
14. Slots
15. Troubleshooting

---

## 1. How it works

The parts that make the picture are called **nodes**. Nodes in a row from left to right are a **chain**. The **source** at the head draws a picture, and each node after it changes the picture made so far, in order. The order matters. Rotating and then repeating gives a different picture from repeating and then rotating.

The one node that your controls act on is the **focus**. On the screen it is filled with amber. K1 to K4 control the focused node, and a new node goes in just after the focus.

Some nodes use a second picture. The short chain that makes the second picture is a **branch**. A branch starts with its own source, and the node just after the branch takes it in. On the screen, a line runs under the branch and the node that takes it.

You can have 4 chains. The place for each one is a **buffer**, and the buffers are named o0, o1, o2 and o3 (11. Buffers and feedback).

![The first picture. Blue and amber waves flow and bend. Below are o0, osc, 120.0, the chain osc, noi, mod, +, and the knobs freq 20.0, sync 0.10, offset 0.80. osc is filled with amber, and there is a line under noi and mod](img/screen-first.png "The first chain: osc, noi, mod")

Read this chain, `osc → noi → mod`, from the left like this.

1. `osc` draws waves of vertical stripes.
2. `noi` is a source of noise like clouds. A branch starts here.
3. `mod` takes the noise of the branch, and pushes and bends the waves by its brightness (with a coloured branch, it bends by the strength of red and green. See 7. The nodes). The noise itself does not show.

---

## 2. Install

You need an FM-1, a USB cable that carries data, and a computer with Chrome or Edge.

1. Connect the FM-1 to the computer with the USB cable.
2. Open the [install page](https://hacha.github.io/lumagraft/install/) in Chrome or Edge.
3. Press **Install**. The page asks you to confirm: check **I've backed up, or have nothing to keep.** and press **Install**.
4. The browser asks once to allow MIDI. Allow it.
5. Wait until the page says it is done. It can take several minutes. Then the FM-1 restarts with Lumagraft.

- **Save first.** If Lumagraft is already on the FM-1, a patch that is not saved in a slot (the storage on the device) is lost at restart (14. Slots).
- Do not unplug the cable while it writes.
- You install Lumagraft at your own risk. The slots use a part of the flash memory that another firmware may also use (14. Slots).

If it no longer starts, see 15. Troubleshooting.

**From the command line.** You can also download the package, `lumagraft-X.Y.fwsc`, from [Releases](https://github.com/hacha/lumagraft/releases). Then get a copy of the source with its submodules (`git clone --recurse-submodules https://github.com/hacha/lumagraft`), and run this in its folder, with the path to the package. It needs Python with mido and python-rtmidi.

```
python3 base/tools/fm1_install.py lumagraft-X.Y.fwsc
```

**From the source.** `./install.sh` builds Lumagraft and installs it. What the build needs is in the [README](https://github.com/hacha/lumagraft#build-and-install).

---

## 3. Connect it to a computer

Connect the FM-1 and the computer with a USB cable. The computer sees a camera named **Lumagraft FM-1**. It also sees a MIDI device, and if you send MIDI clock over the same cable, the tempo follows it (12. Tempo).

Choose this camera in an app that can use a webcam. The picture is 16:9, 320 × 180 (inside, it is drawn at 160 × 90 and doubled), at about 30 frames per second.

The camera gets only the picture. The controls below it on the screen do not show there.

Of the 4 buffers, you choose the one to send to the camera with REC. The FM-1 screen shows the buffer you work on, so it can differ from the camera picture (11. Buffers and feedback). On the FX page, however, the screen shows the picture that goes to the camera (13. Effects (FX)).

---

## 4. The screen

At power on, a thin line of light appears on a black screen. Then an animation plays (about 1.6 seconds) in which the words LUMA and GRAFT join along a slanted cut, and after it comes the first screen. If you do not want to wait, touch any button, key or knob (except MASTER). The animation ends at once, and what you did also takes effect. The animation shows only on the FM-1 screen. The camera picture starts after it ends.

From the top, the screen has the picture, the header, the chain and the knobs.

| Area | What it shows |
| --- | --- |
| Picture | The picture of the buffer you work on. On the FX page, the picture that goes to the camera |
| Header | Buffer name, page name, name of the focused node, hints for the controls, tempo |
| Chain | The nodes by their short names, from the left. On the FX page, the chain that goes to the camera |
| Knobs | K1 to K4 of the focused node. On some pages, a list, the slots, effect names and so on instead |

In the hints, **light blue text is the name of a button or knob**, and the grey text to its right is what it does. For example, `OCT+ ADD` means "press OCT+ to add".

### Header

| Shown | Meaning |
| --- | --- |
| o0 to o3 in a box (left) | The buffer you work on. A filled box means it goes to the camera. An outline only means another buffer goes there. On the FX page, the buffer that goes to the camera. Not shown on the slots page |
| Black text on a tag (right next to the box) | The page you are on: `LFO`, `SEQ`, `ENV`, `FX`, `SLOTS`, `DISPLAY` (page 2 of GLO). The knobs page (home) has no tag. The tag is violet for `ENV`, green for `LFO`, pink for `SEQ`, and white for the others |
| Name | The long name of the focused node. When it does not fit with the hints, the short name. Not shown on FX, slots and page 2 of GLO |
| Message | When something happens, its words replace the name for about 1 second |
| `OFF` | The focused node is off |
| `OFF BY lay` | The focused node is in the branch of another node that is off (`lay` in this example). Turning its knobs does not change the picture |
| `ADD HERE`, `ALGORITHM CHOOSE` | An empty place is open. Turn ALGORITHM to choose (6. Build a chain) |
| `OCT+ TAKE IT` | You are choosing a kind. OCT+ confirms |
| `HOLD A KEY: A STEP` | On the SEQ page with no list yet. Hold a white key and turn a knob to make a step (8. SEQ) |
| `PRESS A KEY: A STEP` | On the on/off of the SEQ page with no list yet. Press a white key to make a step (8. SEQ) |
| `OCT+ OCT- LENGTH` | On the SEQ page with a list. OCT+ and OCT− change the number of steps |
| `PRESS OP1 OP2 OR OP3` | On the ENV page with no key attached yet (10. Trigger keys OP1 to OP3 (ENV)) |
| `OCT- REMOVE` | On the ENV page with a key attached, or the LFO page with an LFO. OCT− removes it |
| `HOLD A KEY   ALGORITHM CHOOSE` | The FX page. A held black key takes effect, and ALGORITHM chooses what the knobs change (13. Effects (FX)) |
| Number (right end) | Tempo (BPM) |
| Small `MIDI` (before the tempo) | Following MIDI clock (12. Tempo). Not shown when there is no room |

While a message shows, and while you are on the slots page, the tempo is hidden.

### Reading the chain

| Look | Meaning |
| --- | --- |
| Filled with amber | Focus (for a node that is off, amber text and an amber line below) |
| White name | Source |
| Amber name | Any other node |
| Small marks just above the box (up to 3) | A key, an LFO or a list of steps is attached (table below) |
| Struck through with a horizontal line | Off. When a node that takes a branch is off, one line runs from the source of the branch to that node |
| Line below | A branch and the node that takes it. Amber when the focus is inside, grey when it is outside |
| Faint `+` at the end | An empty place |
| Node with only a white outline | You are choosing it, and it is not in the picture yet |

When the chain is longer than the screen, it slides sideways so that you can see the focus.

Each mark has its own colour and place. They sit at the right end of the box, ENV, LFO and SEQ from left to right, in the order of the buttons on the FM-1. The place of one that is not attached stays empty.

| Colour | Place | Meaning | Page |
| --- | --- | --- | --- |
| Violet | Left | A key OP1 to OP3 is attached (10. Trigger keys OP1 to OP3 (ENV)) | ENV |
| Green | Middle | An LFO is attached (9. LFO) | LFO |
| Pink | Right end | There is a list of steps, knob values or on/off in order (8. SEQ) | SEQ |

A mark shows when any knob of the node has it (violet and pink also when the on/off of the node has a key or a list: violet with no key's name on any knob means a key on on/off, and pink with no list on any knob means a list on on/off). On a node that is off, the marks are darker. The knobs, the page tags and the pictures and bars on each page use the same colours.

### Knobs

The names, values and bars of K1 to K4 are shown. The top row is the hint `OCT+ ADD  OCT- CUT  SEL MOVE  ARP OFF  EDIT UNDO` (add, remove, move with SEL, turn off with ARP, undo with OCT− while you hold EDIT). When the focused node is off, it says `ARP ON`. While you hold **SEL**, the row changes to `SEL +   SELECT MOVE THE NODE` (hold SEL and move with SELECT). While you hold **EDIT**, the row is blank. Words for buttons that have no effect on the focused node are dark (for example, CUT, MOVE and OFF on the source at the head of the chain).

| Look | Meaning |
| --- | --- |
| Green `~` after the name | An LFO is moving it. The green part of the bar is the range of movement, and the white dot is where it is now |
| Violet `OP1`, `OP2`, `OP3` next to the name | That key is attached (10. Trigger keys OP1 to OP3 (ENV)). With an LFO as well, `~OP1`. For a knob with a long name, it is in small letters or at the right of the value row |
| A row of small pink bars instead of the bar | The knob has a list of steps |
| `PICTURE OF o1 - NO KNOBS` | The source is the picture of another buffer (o1 in this example). There are no knobs |
| `o0, ONE FRAME AGO - NO KNOBS` | The source is the picture of its own buffer (o0 in this example), one frame ago. There are no knobs |

![osc in the chain has a green and a pink mark above it. The knob freq shows 4 small pink steps instead of a bar, sync has a green ~ and a bar with a white dot, and offset has an ordinary bar](img/screen-knobs.png "Knobs of a node with a list of steps and an LFO")

---

## 5. Controls and lights

**SEL** is a button and **SELECT** is a knob. They are different controls.

| Control | What it does |
| --- | --- |
| SELECT (knob) | Moves the focus along the chain. After the last node comes `+`. On the FX and slots pages, chooses among the items shown at the bottom of the screen |
| SEL (button) | Hold it and turn SELECT to move the focused node |
| ALGORITHM | Changes the kind of the focused node. On `+`, chooses the node to add. On the SEQ, LFO and ENV pages, goes to another knob. On the FX and slots pages, chooses among the items shown at the bottom of the screen |
| PRESETS | Chooses the buffer to work on |
| K1 to K4 | The knobs of the focused node |
| OCT+ | Opens an empty place after the focus. Confirms the kind you chose |
| OCT− | Removes the focused node. Cancels choosing. Removes the LFO on the LFO page and the key on the ENV page |
| ENV | ENV page (attach keys OP1 to OP3 to knobs). Press again to go back |
| ARP | A short press turns the focused node off or on. A press longer than 0.4 seconds switches it only while held |
| FX | FX page (keys OP1 to OP3, and effects on the picture that goes to the camera). Press again to go back |
| EDIT | Hold it and press OCT− to undo changes to the chain, LFOs and more, OCT+ to redo them. Does nothing alone |
| SEQ | SEQ page. Press again to go back |
| LFO | LFO page. Press again to go back |
| HOME | Goes back to the knobs from any page |
| PLAY | Tap the tempo. While held, adjust the tempo. While following MIDI clock, it only sets beat 1 (12. Tempo) |
| REC | Sends the buffer you work on out to the camera |
| GLO, SAVE | Slots page. Press GLO again there for page 2, where you set the display and MASTER |
| Black keys (1st to 5th from the left) | Choose the group SOURCE, GEOMETRY, COLOR, BLEND or MODULATE and show its list. On the ENV and FX pages, the 3 on the left are the keys OP1 to OP3 |
| White keys (1st to 11th from the left) | Put in a node of the chosen group |
| MASTER | Does nothing at first. When you turn it on in page 2 of GLO, it sets the brightness of the picture sent out to the camera, and fully left is black (11. Buffers and feedback) |

On the SEQ page, the ENV page, the FX page and the 2 pages of GLO, some keys and buttons work differently (8. SEQ, 10. Trigger keys OP1 to OP3 (ENV), 13. Effects (FX), 14. Slots).

### Lights

| Light | Meaning |
| --- | --- |
| Black keys | Dimly lit. The chosen group is fully lit |
| Black keys (ENV page) | OP1 to OP3 are dimly lit. The key attached to the open knob, and keys you hold, are fully lit |
| Black keys (FX page) | All 11 are dimly lit. The ones in effect are fully lit |
| Black keys (SEQ page) | Only dimly lit. None is fully lit |
| Black keys (slots page and page 2 of GLO) | Off |
| White keys | Dim light marks the keys that have a kind in the chosen group. Full light marks the kind of the focused node |
| White keys (ENV and FX pages, and page 2 of GLO) | Off |
| White keys (SEQ page) | Dim light marks the steps in the list (on on/off, the steps that are on), full light marks the current step |
| White keys 1 to 5 (slots page) | Dim light on 1 to 4 marks slots with something in them, and 5 is `NEW`. Full light marks the chosen row |
| PLAY | Blinks on every beat |
| REC | The buffer you work on is going to the camera |
| ENV | You are on the ENV page |
| FX | You are on the FX page |
| ARP | The focused node is off (not lit on FX, slots and page 2 of GLO, or while an empty place is open) |
| OCT+ | An empty place is open, or you are choosing a kind (moving to the `+` at the end with SELECT does not light it by itself) |
| SEQ, LFO | You are on that page |
| GLO | You are on the slots page or page 2 of GLO |
| SAVE | You are on the slots page |

### How the knobs feel

- One click moves the last shown digit by 1. This is the same at any value.
- The faster you turn, the more one click moves (up to 16 times; for some knobs with a very wide range, up to 60 times).
- `repeatX`, `repeatY`, `nSides`, `bins` and `sides` move 1 at a time per click, even when you turn fast.
- On a knob with a centre (the centre is 0, or 1 for ratio knobs), the value stops once at the centre when you try to pass it fast.

---

## 6. Build a chain

Building chains is the heart of this instrument. Start from the first chain, `osc noi mod`, and try these in order.

If something is saved in a slot, that patch appears at power on (14. Slots). In that case, the chain differs from the description below.

### Try it first

1. At power on, the focus is on `osc` in buffer o0.
2. Turn K1 (freq). The number of stripes changes.
3. Turn SELECT to the right. The focus moves to `noi`, then `mod`. The knobs shown change to those of that node.
4. On `mod`, turn K1 (amount). The way the picture bends changes.
5. Turn SELECT all the way to the left to go back to `osc`.

### Where a node goes

A new node goes **just after the focus**. The same kind works differently depending on where it goes. In `osc noi mod`, adding a node that moves positions (GEOMETRY) works like this.

| Focus | What changes |
| --- | --- |
| `osc` | Only the waves. `mod` then bends them |
| `noi` | Inside the branch. The noise that drives the bending changes |
| `mod`, or the `+` at the end | The whole picture after bending |

### Adding a node

1. Use SELECT to put the focus on `osc`.
2. Press the 2nd black key (GEOMETRY). The list of that group appears where the knobs were.
3. Press the 6th white key. `kaleid` (kaleidoscope) goes in after `osc`, and the focus moves to it.
4. Turn K1 (nSides).

![The list of GEOMETRY. Laid out like the keys: at the top, the 5 group names split into 3 and 2, and below them rot, sca, pix, rep, mrep, kaleid, scr and mirror in one row. Every name slants up to the right, and GEOMETRY is black text on an amber band](img/screen-kinds.png "Press a black key to see the list of its group")

- The names in the list are laid out like the keys on the device. The groups are at the top, the 1st to 5th black keys from the left (in clusters of 3 and 2). Below are the kinds of that group, the 1st to 11th white keys from the left. Read each name slanting up and to the right from the mark that shows its key.
- In GEOMETRY, from the 1st white key they are rot, sca, pix, rep, mrep, kaleid, scr and mirror. White keys with no kind have no name.
- Press the same black key again to close the list. The chosen group stays chosen, so from then on a white key alone adds a node.
- Just after power on, GEOMETRY is chosen.

A chain can hold up to 24 nodes.

### Removing

With the focus still on `kaleid`, press **OCT−**, and `kaleid` is gone. Next, press the 7th white key. `scr` (scroll) goes in instead, and the picture starts to drift slowly sideways. The chain is now `osc scr noi mod`.

- If you press OCT− on a node that takes a branch, or on the source of a branch, the **whole branch** goes.
- You cannot remove the source at the head of the chain (`THE SOURCE STAYS`).

### Opening an empty place (OCT+)

You can add a node while you check the kind on the screen.

1. Put the focus on `scr` and press **OCT+**. A `+` opens after it, and the header says `ADD HERE`.
2. Press the 3rd black key (COLOR).
3. Turn **ALGORITHM** one click. `bri` appears with a white outline. Turn more to go round the kinds in the group in order.
4. Confirm with **OCT+**. To cancel, use **OCT−**. Cancel it this time.

![An amber + is open after osc and scr in the chain, followed by noi and mod. The header shows ADD HERE and ALGORITHM CHOOSE, and the list of GEOMETRY is below](img/screen-place.png "An empty place opened with OCT+")

![bri appears with a white outline after osc and scr in the chain, and the header shows brightness and OCT+ TAKE IT. In the list below, the group COLOR and the kind bri are black text on amber slanted bands](img/screen-pick.png "Choosing bri with ALGORITHM. It is not in the picture yet")

- The first click of ALGORITHM shows the kind you last added from that group. In a group you have not added from yet, it shows the first kind.
- If you choose nothing and press OCT+ again on the open `+`, the kind you last added is chosen in the same way.
- While an empty place is open, pressing a white key also puts in that kind at once.
- **Shortcut:** hold OCT+, turn ALGORITHM, and let go to confirm.

If you move the focus past the last node with SELECT, you reach the `+` at the end. You can choose there in the same way. To leave the `+` at the end, turn SELECT to the left (pressing OCT− there only shows `NO NODE HERE`).

### Changing the kind (ALGORITHM)

Turn ALGORITHM with the focus on a node, and another kind from the same group appears with a white outline. The picture does not change yet.

| Action | Result |
| --- | --- |
| OCT+ | Confirms and swaps the node |
| White key | Swaps to the kind of that key at once |
| OCT−, SELECT, HOME | Cancels without a change |
| Black key | Goes to another group you can swap to |

You can swap between GEOMETRY and COLOR, and between BLEND and MODULATE. A source can change only to a source. In the list, the names of groups that do not fit are dimmed, and pressing such a black key shows `ANOTHER KIND OF NODE`.

The knobs of the new kind start at the first values of that kind. The lists of steps, LFOs and keys OP1 to OP3 that were attached are gone.

### Changing the source

Choose the 1st black key (SOURCE) and press a white key. No node is added; instead, the source of the picture where the focus is gets replaced. Inside a branch, that is the source of the branch. Otherwise it is the source at the head. The knobs of the new source start at their first values.

### Moving

Hold **SEL** and turn **SELECT** to move the focused node back and forth in the chain.

- If you move a node that takes a branch, or the source of a branch, the whole branch moves with it.
- You cannot move the source at the head of the chain.

### Turning a node off (ARP)

Press **ARP** briefly, and the focused node stops working. It stays in the chain, struck through with a line. Press again to bring it back.

- Hold **ARP** longer than 0.4 seconds, and it switches only while you hold it, then returns when you let go. A node that is off is on only while you hold it.
- The switch happens at the moment you press.
- When you hold and then return, the patch counts as unchanged. Just after you load a slot, you can still hold EDIT and press OCT− to go back to the patch before.
- If you move the focus while holding, the node that returns is the one you pressed on.
- You cannot turn off a source (`THE SOURCE STAYS`). While a `+` is open, it shows `NO NODE HERE`.
- You can use it on home and on the LFO, SEQ and ENV pages. It does nothing on FX, slots and page 2 of GLO.
- A node with an on/off list made in SEQ comes and goes by the list only while it is on (8. SEQ).

When you turn off a node that takes a branch (BLEND or MODULATE), the branch no longer shows either. One line runs through the chain, from the source of the branch to that node. Put the focus on a node in the branch, and the header shows the node that stops it next to the name, like `OFF BY lay`. Turning its knobs does not change the picture. To bring it back, put the focus on the node that stops it (`lay` in this example) and press ARP.

![In the chain osc, scr, noi, mod, sha, lu, lay, one horizontal line runs from sha to lay. The focused sha is shown in amber text with an amber line below, and the header shows o0, shape, OFF BY lay](img/screen-off.png "lay is off, and the focus is on sha inside the branch")

### Undo and redo (EDIT with OCT−, OCT+)

Hold **EDIT** and press **OCT−** to undo what the table below lists as undone, one at a time, newest first. Hold **EDIT** and press **OCT+** to redo them one at a time. Each buffer keeps up to 12 of them, all kinds together; very large patches may keep fewer (nodes taken out wait in a store that all four buffers share). EDIT alone does nothing.

- It works on the knobs, LFO, SEQ and ENV pages, and while you choose a kind. While you hold EDIT, the header shows `OCT- UNDO   OCT+ REDO`.
- While you choose a kind or a `+` is open, it first closes that (the kind is not taken).
- When you make a new change that can be undone, the changes to redo are lost. A change that cannot be undone keeps them.
- Undoing or redoing an LFO, a key or the length of a list moves the focus to that node and selects that knob. The header reads `UNDO LFO`, `UNDO ENV` or `UNDO SEQ` (`REDO LFO` and so on when you redo). For the chain it reads `UNDO` or `REDO`.
- In a list of steps, each press of OCT− or OCT+ uses 1 of the 12. Taking a long list away with OCT− uses up many of them. A step removed with OCT− comes back with its value.

| Undone | Not undone |
| --- | --- |
| Adding, removing, moving and changing the kind of nodes | Values you set by turning (knob values, RATE, FROM, TO, DECAY, step values, fast, smooth and so on) |
| Putting an LFO on or removing it (OCT−, or K1 from or to OFF) | Changing one form of LFO to another |
| Attaching, changing or removing a key OP1 to OP3 (on/off too) | ARP off and on |
| Changing the length of a list of steps (OCT−, OCT+, tapping a white key, or turning a knob with a step held so that the list grows; on/off lists too) | Switching a step of an on/off list on or off |

There is one exception. Just after you load a slot, or just after you start over with `NEW`, holding EDIT and pressing OCT− goes back to the whole patch from before (14. Slots). This works until you change something, and while you hold EDIT the header shows `OCT- GOES BACK`. There is no redo for this, so load the slot or use `NEW` again.

### Making a branch

When you add a BLEND or MODULATE node, a branch comes with it. Try it.

1. Use SELECT to put the focus on `mod` (or on the `+` at the end).
2. Press the 4th black key (BLEND).
3. Press the 2nd white key (`lay`). The 3 nodes `sha`, `lu` and `lay` go in, and the focus moves to `sha`, the source of the branch.
4. A white triangle lies over the current picture. Turn K2 (radius) to change its size.

![A white triangle lies over bending waves. The chain is osc, scr, noi, mod, sha, lu, lay, with one line under noi and mod and another under sha, lu and lay, and sha is focused. The knobs are sides 3, radius 0.30, smoothing 0.01](img/screen-branch.png "A triangle branch laid on with lay")

`lu` comes along to make the dark parts around the triangle see-through.

| Node you add | What the branch starts with |
| --- | --- |
| mod, modRot, modSca | noi (scale 3) |
| mask | sha |
| lay | sha and lu |
| ble, add, sub, mul, diff, screen | osc (freq 40) |

The `noi` and `osc` of a branch start at lower values than when you add them alone (scale 10, freq 60). This makes the bending smoother, and keeps the branch from lining up with the original `osc` and cancelling it.

You can build inside a branch just like an ordinary chain.

- Change the source of a branch with a white key of SOURCE, or with ALGORITHM.
- To change **only the branch**, put the focus on the source of the branch or on a node inside it, and add there. If you add after the node that takes the branch, you change the whole combined picture.
- You can make a branch inside a branch. They can nest up to 3 deep (`BRANCHES: 3 DEEP AT MOST`).

---

## 7. The nodes

There are 41 kinds of node in 5 groups. "Key" is the number of the white key (from the left) that you press when that group is chosen. In the knob column, the value in ( ) is the first value. In the name column, the word in ( ) is the long name shown in the header.

The names of the nodes, their arguments and what they do follow the functions of [hydra](https://hydra.ojack.xyz), the live-coding video synth. The short names follow its fork [hacha/hydra-synth](https://github.com/hacha/hydra-synth).

> **About flashing light:** Some combinations make the picture flash fast. This happens when you set the scale of `noi1` high, when you add `inv` to a buffer that reads itself (11. Buffers and feedback), and when you move values that affect brightness, such as `bri`, `thr`, `sol` or the amount of a BLEND, with a fast SEQ or a SQUARE or RANDOM LFO, or when you tap the keys OP1 to OP3 fast (10. Trigger keys OP1 to OP3 (ENV)). Flashing pictures can affect people with photosensitive epilepsy, so tell the people watching and use these with care.

### SOURCE (black key 1)

| Key | Name | What it does | Knobs: range (first value) |
| --- | --- | --- | --- |
| 1 | `osc` (osc) | Waving vertical stripes. freq is the number of stripes, sync is the speed of movement (negative goes backwards, 0 stands still), offset shifts red, green and blue apart to give colour | K1 freq 0 to 240 (60), K2 sync -2.5 to 2.5 (0.1), K3 offset 0 to 6.4 (0) |
| 2 | `noi` (noise) | Smooth noise like clouds. scale is how fine it is, offset is how fast it changes (0 stands still) | K1 scale 0 to 60 (10), K2 offset 0 to 2.5 (0.1) |
| 3 | `noi1` (noise1) | The whole screen is one shade of grey that wanders between light and dark. scale is the speed, offset moves it ahead | K1 scale 0 to 8 (1), K2 offset 0 to 12.8 (0) |
| 4 | `vor` (voronoi) | A pattern of cells with different brightness. scale gives more, smaller cells, speed makes them move faster, and blending makes each cell darker away from its centre | K1 scale 0 to 40 (5), K2 speed 0 to 3 (0.3), K3 blending 0 to 1.27 (0.3) |
| 5 | `sha` (shape) | A white shape on black. sides is the number of sides, radius is the size, smoothing blurs the edge | K1 sides 2 to 12, 100 (3), K2 radius 0 to 1.27 (0.3), K3 smoothing 0 to 2 (0.01) |
| 6 | `grad` (gradient) | Redder to the right, greener to the top. Raise speed and blue comes and goes (at 0 it stops with the blue it has then) | K1 speed 0 to 8 (0) |
| 7 | `sol` (solid) | A fill of one colour. r, g and b make the colour, a is the opacity (it matters in a lay branch) | K1 r 0 to 1.27 (1), K2 g 0 to 1.27 (0), K3 b 0 to 1.27 (0), K4 a 0 to 1.27 (1) |
| 8 | `o0` (o0) | The picture of buffer o0 | None |
| 9 | `o1` (o1) | The picture of buffer o1 | None |
| 10 | `o2` (o2) | The picture of buffer o2 | None |
| 11 | `o3` (o3) | The picture of buffer o3 | None |

- A `sides` of 100 is a circle.
- `osc` is grey when offset is 0. Raise offset to get colour.
- o0 to o3 have no knobs. If you choose your own buffer, you get your own picture from one frame ago (11. Buffers and feedback).

### GEOMETRY (black key 2)

A GEOMETRY node works on everything before it in that picture.

| Key | Name | What it does | Knobs: range (first value) |
| --- | --- | --- | --- |
| 1 | `rot` (rotate) | Rotates. angle is in radians (3.14 is half a turn), speed keeps it turning (at 0 it stops at that angle) | K1 angle -3.15 to 3.15 (0.5), K2 speed -4 to 4 (0) |
| 2 | `sca` (scale) | Zooms in and out. amount above 1 enlarges, below 1 shrinks. xMult and yMult act on width or height only | K1 amount 0.1 to 10 (1.5), K2 xMult 0.25 to 4 (1), K3 yMult 0.25 to 4 (1) |
| 3 | `pix` (pixelate) | Mosaic. pixelX and pixelY are the number of squares across and down | K1 pixelX 2 to 160 (20), K2 pixelY 2 to 160 (20) |
| 4 | `rep` (repeat) | Makes it small and tiles it. repeatX and repeatY are the counts, offsetX shifts every other row sideways, offsetY shifts every other column vertically | K1 repeatX 1 to 12 (3), K2 repeatY 1 to 12 (3), K3 offsetX 0 to 1.27 (0), K4 offsetY 0 to 1.27 (0) |
| 5 | `mrep` (mirrorRepeat) | Like rep, but each border joins as a mirror image. curve bends the inside of each tile, offsetX shifts every other row sideways | K1 repeatX 1 to 12 (3), K2 repeatY 1 to 12 (3), K3 curve 0.12 to 8 (1), K4 offsetX 0 to 1.27 (0) |
| 6 | `kaleid` (kaleid) | Kaleidoscope. nSides is the number of faces, smoothness rounds the folds, amount is the strength (0 is none, 1 is full) | K1 nSides 1 to 12 (4), K2 smoothness 0 to 1.27 (0), K3 amount 0 to 1.27 (1) |
| 7 | `scr` (scroll) | Shifts (0.50 is half way). What goes off one side comes in from the other. speedX and speedY keep it moving (at 0 it stops where it is). When just added, it drifts slowly sideways | K1 scrollX -1.26 to 1.26 (0), K2 scrollY -1.26 to 1.26 (0), K3 speedX -2 to 2 (0.1), K4 speedY -2 to 2 (0) |
| 8 | `mirror` (mirror) | Mirrors the part to the left of the axis onto the right side. axis 0.50 is the centre | K1 axis 0 to 1.27 (0.5) |

### COLOR (black key 3)

| Key | Name | What it does | Knobs: range (first value) |
| --- | --- | --- | --- |
| 1 | `bri` (brightness) | Makes it brighter or darker | K1 amount -1.26 to 1.26 (0.2) |
| 2 | `cont` (contrast) | Contrast (1 is no change) | K1 amount 0 to 13 (1.6) |
| 3 | `sat` (saturate) | Strength of colour (1 is no change, 0 is grey) | K1 amount 0 to 13 (2) |
| 4 | `hue` (hue) | Rotates the hue (1.00 is a full circle) | K1 hue 0 to 1.27 (0.4) |
| 5 | `col` (color) | Multiplies r, g and b separately. Below 0, that colour is inverted. a is the opacity | K1 r -2.52 to 2.52 (1), K2 g -2.52 to 2.52 (0.52), K3 b -2.52 to 2.52 (0.2), K4 a -2.52 to 2.52 (1) |
| 6 | `colama` (colorama) | Pushes hue, saturation and brightness on together so that they wrap round. Loud colours and stripes | K1 amount 0 to 1.5 (0.1) |
| 7 | `pstr` (posterize) | Fewer tones. bins is the number of levels, gamma is where the steps fall | K1 bins 1 to 16 (3), K2 gamma 0.2 to 5 (0.6) |
| 8 | `thr` (thresh) | Turns it into black and white only. threshold is the boundary, tolerance is how soft the boundary is | K1 threshold 0 to 1.27 (0.5), K2 tolerance 0 to 1.27 (0.04) |
| 9 | `inv` (invert) | Inverts. 1.00 inverts fully, 0.50 is flat grey | K1 amount 0 to 1.27 (1) |
| 10 | `lu` (luma) | Makes dark parts black and see-through (for lay). threshold is the boundary, tolerance is the softness | K1 threshold 0 to 1.27 (0.5), K2 tolerance 0 to 1.27 (0.1) |
| 11 | `shift` (shift) | Adds to r, g and b. What goes over the top counts up from black again | K1 r 0 to 1.27 (0.5), K2 g 0 to 1.27 (0), K3 b 0 to 1.27 (0) |

On a grey picture, `hue` and `sat` do nothing. Add colour with the offset of `osc`, or with `grad`, `sol`, `col`, `colama` or `shift`.

### BLEND (black key 4)

Lays the picture of the branch over the picture made so far. amount is the strength.

| Key | Name | What it does | Knobs: range (first value) |
| --- | --- | --- | --- |
| 1 | `ble` (blend) | Mixes the 2 pictures (0.50 is half and half) | K1 amount 0 to 1.27 (0.5) |
| 2 | `lay` (layer) | Puts the branch on top. Where the branch is see-through, you see what is below | K1 amount 0 to 1.27 (1) |
| 3 | `add` (add) | Adds them together | K1 amount 0 to 1.27 (1) |
| 4 | `sub` (sub) | Subtracts the branch | K1 amount 0 to 1.27 (1) |
| 5 | `mul` (mult) | Multiplies them (the darker one wins) | K1 amount 0 to 1.27 (1) |
| 6 | `diff` (diff) | Difference | K1 amount 0 to 1.27 (1) |
| 7 | `screen` (screen) | The brighter one wins, softly | K1 amount 0 to 1.27 (1) |
| 8 | `mask` (mask) | Keeps the picture only where the branch is bright | K1 amount 0 to 1.27 (1) |

### MODULATE (black key 5)

The picture of the branch does not show. Its brightness bends the picture made so far.

When the branch has colour, `mod` and `modSca` act sideways by the strength of red and vertically by the strength of green, and `modRot` uses only the strength of red.

| Key | Name | What it does | Knobs: range (first value) |
| --- | --- | --- | --- |
| 1 | `mod` (modulate) | Pushes and shifts the picture | K1 amount -2.5 to 2.5 (0.2) |
| 2 | `modRot` (modulateRotate) | Rotates the picture. The angle (radians) is brightness of the branch (red for a coloured branch) × multiple + offset | K1 multiple -6.3 to 6.3 (1), K2 offset -3.15 to 3.15 (0) |
| 3 | `modSca` (modulateScale) | Zooms in and out. The factor is brightness of the branch × multiple + offset | K1 multiple -6.3 to 6.3 (0.5), K2 offset -6.3 to 6.3 (1) |

---

## 8. SEQ

SEQ puts up to 16 values of one knob in a list and goes through them in time with the tempo. Each entry in the list is called a **step**. It is not a sequencer that makes rows of notes. You can put a node's on and off in steps in the same way (see "A node on and off (on/off)" below).

If you move a value that affects brightness with a fast list of steps, the picture flashes (see "About flashing light" in 7. The nodes).

### Try it

Change the number of stripes (freq) of `osc` in the first chain with steps.

1. Use SELECT to put the focus on `osc`, and turn K1 (freq) a little. SEQ opens the list of the knob you touched last.
2. Press **SEQ**. The top row shows the knob names of this node (`freq`, `sync`, `offset`) in order from K1, and the list of the amber `freq` is open.
3. Hold the 2nd white key. The top row reads `STEP 2`, and the bottom row changes to the names and values that K1 to K4 can write. While holding, turn K1 a long way to the right to raise the value of the 2nd step.
4. Give the 3rd and 4th white keys other values in the same way. You now have a list of 4 steps, and it starts to run through them. The 1st step stays at the value of the knob.
5. Turn K2 (smooth) to the right, and the steps join smoothly.
6. Tap **PLAY** once, and it starts from the 1st step.
7. Press SEQ again to close the page. The list keeps running.

![The SEQ page before any value is set. The header has the pink SEQ tag. The top row shows freq, sync and offset with freq in amber, and below it are empty step lines, fast 1, smooth 0.00, ease linear with a grey slanted line, and offset 0.00. The header reads HOLD A KEY: A STEP](img/screen-seq-empty.png "A list just opened")

![The SEQ page with a list of 4 steps. The header has the pink SEQ tag. There is a pink dot to the left of freq, and below are 4 pink bars of different heights. The header reads OCT+ OCT- LENGTH. osc in the chain has a pink mark above it too](img/screen-seq.png "A list of 4 steps")

![The SEQ page with the 3rd step held. The header has the pink SEQ tag. The top row reads STEP 3, the 3rd of the pink bars is white, and in the bottom row freq 40.1 is white while sync 0.10 and offset 0.80 are grey](img/screen-seq-step.png "Hold a step, and the bottom row changes to the values K1 to K4 can write")

### Reading the screen

The bottom row always shows **what K1 to K4 change right now**.

| | No white key held | A white key held |
| --- | --- | --- |
| Top row | The knob names of the node, then `on/off` (not for sources). Amber is the knob whose list is shown as bars. A pink dot on the left marks a knob that has a list | `STEP` and the number of the held step |
| Bars (pink) | The list of the amber knob | The held step is white |
| Bottom row | fast, smooth, ease, offset (how the list moves) | The knob names of the node, and their values at that step |

A grey value while you hold a step means that the list of that knob does not have that step yet. The value is that of the knob. When you hold several keys, the values of the rightmost step are shown.

### Working with steps

| Action | Result |
| --- | --- |
| ALGORITHM | Goes to the list of another knob of the same node. After the last knob comes `on/off` |
| Hold a white key (1st to 16th) and turn a knob | Sets the value of the knob you turn at that step. If you turn another knob, the page moves to that knob too |
| Hold several white keys and turn | Changes all the held steps together |
| Tap a white key without turning a knob | The list grows to that step (it never gets shorter) |
| OCT+ | Adds 1 step (a copy of the last one) |
| OCT− | Removes 1 step. When all are gone, the list is gone |
| Hold EDIT and press OCT−, OCT+ | Undoes or redoes the last change (the length of the list included) |
| SEQ or HOME | Goes back to the knobs page. The list keeps running |
| Black key | Leaves the SEQ page and shows the kinds in the group |

New steps made by growing the list with a white key start at the value of the knob.

On the SEQ page, the white keys are steps, and OCT+ and OCT− set the length. Close the page when you want to add or remove nodes.

A step value is kept as its difference from the value of the knob. Turn that knob on the knobs page, and the whole list moves up or down with it.

### How the list moves

While no white key is held, K1 to K4 set how the list moves.

| Knob | Name | What it does |
| --- | --- | --- |
| K1 | fast | Steps per beat: 1/32, 1/16, 1/8, 1/4, 1/3, 1/2, 3/4, 1, 1.5, 2, 3, 4, 6, 8, 12, 16, 24, 32 (first value 1) |
| K2 | smooth | 0.00 switches at once. 1.00 is always gliding (half of the change is before the switching point, half after). In between, the value holds, then changes over that fraction of a step, centred on the switching point (0.50: half a step) |
| K3 | ease | The curve of the glide (table below). The drawing on the right shows the move from the step before (bottom left) to the next step (top right). It has no effect when smooth is 0, so the drawing is grey. If you turn it then, smooth becomes 1.00 |
| K4 | offset | 0.00 to 0.99. The change comes that fraction of a step early |

The picture is drawn at most 30 times a second. At 120 BPM, a beat is 15 frames, so with fast at 16 or more, some steps are skipped without showing (the slower the tempo, the fewer are skipped).

| ease | How it moves |
| --- | --- |
| linear | Constant speed |
| sin | Starts slowly and stops slowly |
| in | Starts slowly and gets faster |
| out | Sets off at once and gets slower |
| inOut | Same shape as sin, with a stronger contrast of slow and fast |

The move is split in half, one half on each side of the switching point. So with in, the move looks late against the beat, and with out it looks early. If that bothers you, adjust it with offset.

A node with a list has a pink mark above the right end of its box in the chain (4. The screen).

### A node on and off (on/off)

Go with ALGORITHM past the last knob, and you reach `on/off`, in the same place as on the ENV page. Here you set in a list of steps whether the node is in or out, and it comes and goes in time with the tempo. Sources do not have it. On a node with 4 knobs (`rep`, `mrep`, `scr`, `col`), `on/off` shows in the top row only once you go there (the knob names move one place to the left).

Add `kaleid` as in "Adding a node" in 6. Build a chain, and try it.

1. With the focus on `kaleid`, press **SEQ**, and turn ALGORITHM to the right to `on/off`.
2. Press the 2nd white key. You get a list of 2 steps, off and on, and the kaleidoscope is out for one beat and in for the next.
3. To bring it in only every fourth beat, press OCT− twice to remove the list, then press the 4th white key.

![The SEQ page of the on/off of kaleid. The header has the pink SEQ tag, kaleid and OCT+ OCT- LENGTH. The top row shows nSides, smoothness, amount and on/off in amber, with a pink dot to the left of on/off. Below are 4 pink bars, high, low, high, low, then KEYS 1 TO 16: ON, OFF, fast 1 and offset 0.00. kaleid at the end of the chain is filled with amber and has a pink mark above it](img/screen-seq-onoff.png "A list that brings kaleid in every other beat")

This page works differently from the list of a knob.

| Action | Result |
| --- | --- |
| Press a white key (1st to 16th) | Swaps that step between on and off, the moment you press |
| Press a white key past the end of the list | The list grows to that step. The step you press is on, the ones in between are off |
| OCT+ | Adds 1 step like the last one (the very first one is on) |
| OCT− | Removes 1 step. When all are gone, the list is gone and the node is on as usual |
| K1, K4 | fast and offset (as in "How the list moves") |

- There is no smooth or ease, and K2 and K3 do nothing. Holding a white key and turning K1 to K4 does not set knob values. To make steps for a knob, go back to it with ALGORITHM.
- A high pink bar is on, a low one is off. On the white keys, steps that are on are lit dim, and the current step is lit fully.
- The header reads `PRESS A KEY: A STEP` with no list, and `OCT+ OCT- LENGTH` with one.
- The list counts only while the node is on. Turn it off with ARP, and it stays off (bring it back with ARP, and it follows the list again). With a key on on/off on the ENV page, it follows the list only while the key has the node on.
- The line through the chain, `OFF` in the header and the ARP light show ARP and the key only. They do not change with the steps.
- A node that takes a branch (BLEND or MODULATE) comes and goes with its whole branch.
- After you have been on `on/off`, SEQ and ENV open on it again until you turn a knob on home (or open the LFO page).
- Changes to the length of the list (making and removing it included) can be undone. Switching a step on or off cannot, so press it again.
- As with other lists, it is saved in slots, and `REVERSE` and `RUSH` on the FX page act on it.
- If you bring a node that changes brightness in and out with a fast list, the picture flashes (see "About flashing light" in 7. The nodes).

---

## 9. LFO

An LFO moves one knob back and forth between 2 values by itself.

Press **LFO**, and, as with SEQ, the LFO of the knob you touched last opens. ALGORITHM moves to another knob. If the knob has a list of steps, the LFO works on top of the list.

| Knob | Name | What it does |
| --- | --- | --- |
| K1 | FORM | OFF, SINE, TRI, RAMP, SQUARE, RANDOM (a new value each cycle), DRIFT (glides to each new value) |
| K2 | RATE | Length of one cycle: 1/16, 1/8, 1/4, 1/2, 1 BAR, 2 BARS, 4 BARS, 6 BARS, 8 BARS, 12 BARS, 16 BARS, 24 BARS, 32 BARS (first value 1 BAR = 4 beats) |
| K3 | FROM | One end of the movement |
| K4 | TO | The other end of the movement |

- A small picture of the chosen form shows to the right of the label `FORM`. Time goes from left to right, the bottom is FROM and the top is TO. SINE, TRI, RAMP and SQUARE show one cycle. RANDOM and DRIFT show five cycles as an example (the real values differ each time). At OFF it is a flat grey line, otherwise it is green. The bar from FROM to TO is green too.
- The first time you turn FORM away from OFF, FROM and TO are also set around the current value of the knob.
- Set FORM back to OFF, and you get the value of the knob itself.
- To remove the LFO, press **OCT−** (turning K1 left to OFF does the same). RATE, FROM and TO stay, so turning FORM again brings the same movement back. While there is an LFO, the header shows `OCT- REMOVE`. With no LFO, OCT− only shows `NO LFO HERE`.
- If FROM is larger than TO, the direction is reversed.
- Hold **SEL** and turn K3 or K4, and FROM and TO move symmetrically around the value of the knob.
- Turn that knob on the knobs page, and FROM and TO move with it.

![The LFO page. The header has the green LFO tag, and osc in the chain has a green and a pink mark above it. Under sync 0.10 and the hint SEL FROM AND TO TOGETHER are FORM SINE, RATE 1 BAR, FROM 0.05 and TO 0.15. The header reads OCT- REMOVE after osc. A small green picture of a sine wave is to the right of FORM, and the bar from FROM to TO is green](img/screen-lfo.png "sync swinging between 0.05 and 0.15")

If you use SQUARE or RANDOM at a fast RATE on brightness, the picture flashes (see "About flashing light" in 7. The nodes).

On the LFO page, unlike the SEQ page, the white keys and OCT+ still change the chain, and they also close the page and go back to home. OCT− does not remove the node, it removes the LFO. Holding EDIT and pressing OCT− still undoes here, and it can bring a removed LFO back.

---

## 10. Trigger keys OP1 to OP3 (ENV)

The 1st, 2nd and 3rd black keys from the left are the keys **OP1**, **OP2** and **OP3** (the same names as printed on the device), and you decide what they do. Attach knobs to a key, and the moment you press it, those knobs jump to their **TO** values and stay there while you hold. When you let go, they return over the **DECAY** time to where they were (the knob value with its list of steps and LFO applied). OP1 to OP3 work on the ENV page and the FX page. On home (the knobs page) and elsewhere, the black keys choose a group as before.

> **About flashing light:** If you tap fast on a key that has a brightness knob attached, the picture flashes. Read "About flashing light" in 7. The nodes before you use this.

### Try it

Make the triangle you laid on in "Making a branch" in 6. Build a chain larger only while you hold a key.

1. Use SELECT to put the focus on `sha`, and turn K2 (radius) a little. ENV opens the page of the knob you touched last.
2. Press **ENV**. The ENV page of `radius` opens.
3. Hold the 1st black key (**OP1**). OP1 is attached to radius, takes effect at once, and the triangle grows. Let go, and it returns.
4. Turn K4 (TO) to set the size it grows to.
5. Turn K2 (DECAY) to the right, then press and release OP1. Now the triangle returns slowly.
6. Press **HOME** to go back to home. `OP1` shows next to the name of radius.
7. Press **FX** and hold OP1. It works the same way on the FX page.

![The ENV page. Under a white triangle that has grown are the header (o0, the violet ENV tag, shape, OCT- REMOVE, 120.5) and the chain, where sha is amber with a violet mark above it. Below are radius 0.31, the hint ALGORITHM ANOTHER KNOB, KEY OP1, DECAY 0.20 S, TO 0.86 (with a small +0.55 at the top right) and their bars. The range up to TO is violet](img/screen-env.png "OP1 attached to the radius of sha")

Another example. Go back with **HOME** and turn SELECT right to the `+` at the end (with the focus still on `sha`, it would go into the branch, and only the triangle would become a kaleidoscope). Add `kaleid`, set K3 (amount) to 0.00, press **ENV**, then press **OP2**, and set K4 (TO) to 1.00. It is a kaleidoscope only while you hold OP2.

### Controls on the ENV page

Turn a knob and then press **ENV**, and the ENV page of that knob opens. As with LFO and SEQ, it is the page of the knob you touched last.

| Knob | Name | What it does |
| --- | --- | --- |
| K1 | KEY | OFF, OP1, OP2, OP3. Chooses a key like pressing it does, but without triggering it |
| K2 | DECAY | Time to return after you let go. 0.00 to 4.00 seconds, in steps of 0.01 (first value 0.20) |
| K4 | TO | Where it goes while you hold the key |

| Action | Result |
| --- | --- |
| Hold OP1, OP2 or OP3 | Attaches the key you press to the open knob. It takes effect at once |
| OCT− | Removes the key. Does not remove the node (with no key, `NO KEY HERE`) |
| ALGORITHM | Goes to another knob of the same node. After the last knob comes `on/off` |
| ENV, HOME | Goes back to home |
| SELECT | Moves the focus to another node. The page stays open, but on the `+` at the end or on o0 to o3 it closes and goes back to home |
| OCT+ | Opens an empty place after the focus and goes back to home |
| ARP | Turns the focused node off or on (6. Build a chain) |

K3, the white keys and the other black keys do nothing on this page. With no key attached, K2 and K4 do nothing either.

- **Press OP1 to OP3 on the ENV page, and the key of the open knob changes to the key you pressed.** To play the keys without changing what is attached, use the FX page.
- While there is no key yet, the header says `PRESS OP1 OP2 OR OP3`, and where the knobs were you see `OP1 OP2 OP3: BLACK KEYS 1 TO 3.` and `PLAYED HERE, AND ON THE FX PAGE`. Once a key is attached, the header says `OCT- REMOVE`.
- It goes there at once, and only the return takes the DECAY time. Press again on the way back, and it jumps to TO at once again. At 0.00, it returns the moment you let go.
- Each knob has its own DECAY. Two knobs on the same key can return at different speeds.
- Key assignments, TO and DECAY are saved in slots (14. Slots).
- A knob has only one key. A key can have any number of knobs and nodes, including ones from other buffers.
- The first time you attach a key, TO is set away from the current value.
- A knob with a key shows like a violet `OP1` next to its name on home. A knob with an LFO too shows `~OP1`. The node in the chain also gets a violet mark above its box.
- The bar at the lower right shows the span between the knob value and the target. The white mark is where it is now.

### The target (TO)

TO is kept as its difference from the value of the original knob. This is the same as FROM and TO of an LFO, and the steps of SEQ.

- The screen shows the value it arrives at in large figures, and the difference small at the top right (`0.86` and `+0.55` in the picture above).
- Turn the original knob, and the target moves with it. If you want it to always go to a fixed value (0, for example), set TO again after you turn the original knob.
- When the target goes past the end of the knob range, it stops at the end. Put the original knob back, and the original difference returns.
- On a knob with an LFO or a list of steps, the movement continues while you hold the key, and all of it shifts by the difference (it stops at the ends of the range).
- TO and DECAY are remembered even after you remove the key (if you save with the key removed, they are not kept in the slot).

### A node on and off (on/off)

Go with ALGORITHM past the last knob, and you reach `on/off`, which attaches the node itself to a key instead of a knob. Use it to bring in and take out a node that has no strength knob, such as `mirror`, with a key. Sources do not have it.

- With a key attached, the node is **on only while you hold the key**. It is off while you do not, so it is struck through in the chain.
- Turn K4 (TO) to the left to `OFF`, and it is the reverse: off only while held. Turn it to the right to go back to `ON`.
- Remove the key with OCT−, and the node is on (with an on/off list, it follows the list).
- A short press of ARP on a node with a key swaps what it does when released and when held.
- on/off has no DECAY. It switches at once.
- On the SEQ page, on/off can also have a list of steps. The list counts only while the key has the node on (see "A node on and off (on/off)" in 8. SEQ).

---

## 11. Buffers and feedback

Each of the buffers o0 to o3 holds a chain of up to 24 nodes.

| You want to | Action |
| --- | --- |
| Choose the buffer to work on | Turn PRESETS. The FM-1 screen shows its picture |
| Choose the buffer to send to the camera | Press REC on the buffer you work on |
| Use the picture of another buffer | Choose black key 1 (SOURCE), then white keys 8 to 11 (o0 to o3) |
| Change the brightness of the picture you send out | Turn on MASTER in page 2 of GLO, then turn MASTER |

Just after power on with empty slots, o0 is `osc noi mod`, o1 is `noi`, o2 is `sha` (a triangle) and o3 is `vor`.

Only the buffers in use are drawn (the one on the screen, the one going to the camera, and those they read). Buffers not in use add no load.

### Brightness of what you send out (MASTER)

**MASTER** does nothing at first. Turn on K4 (`MASTER`) in page 2 of GLO (14. Slots), and it sets the brightness of the picture sent out to the camera. Fully right is the brightness as it is, turning left darkens it, and fully left is black.

- What gets darker is the camera picture, and on the FM-1 screen, the picture of the buffer that goes to the camera.
- Buffers that do not go to the camera stay bright on the screen. You can prepare the next picture while the one you send out is black.
- It darkens the picture after the effects (13. Effects (FX)). The white of `STROBE` too.
- Only the picture sent out changes. It does not affect chains or feedback.
- The brightness is not kept in slots. While MASTER is on, the brightness follows the position of the knob, after loading and after power on.
- Turn K4 off, and the brightness is as it is, wherever the knob sits.

### Feedback

Inside a buffer, make the buffer itself a source, and you get its own picture from one frame ago. This makes trails. The steps below are an example where a triangle flows sideways and leaves a tail. Try it when the slots are empty and o2 is in its first state.

1. Move to **o2** with PRESETS. There is a triangle.
2. Black key 2, white key 7 (`scr`). The triangle starts to drift slowly sideways. Set speedX to 0.30 to make it flow faster.
3. Black key 4, white key 7 (`screen`). An `osc` branch appears.
4. Black key 1, white key 10 (`o2`). The branch becomes o2 itself, one frame ago.
5. Black key 3, white key 1 (`bri`). Set amount to **-0.04**. It gets a little darker every frame, so the tail fades.
6. Black key 2, white key 2 (`sca`). Set amount to **1.05**. The tail grows larger bit by bit.

The chain is `sha scr o2 bri sca screen`.

![A grey tail stretches a long way to the right from the white triangle on the left. o2 in the header has an outline only, and the chain is sha, scr, o2, bri, sca, screen. sca is focused, with amount 1.05, xMult 1.00, yMult 1.00](img/screen-feedback.png "A triangle with a feedback tail")

If you add `inv` to a buffer that reads itself, light and dark swap every frame and it flashes hard (see "About flashing light" in 7. The nodes).

At this point, the box of o2 is not filled. Press **REC** to send it out to the camera.

---

## 12. Tempo

The tempo you set by hand is 40.0 to 240.0 BPM, and it starts at 120. Lists of steps and LFOs move in time with it. It can also follow an outside MIDI clock ("MIDI clock" below). The table below is for when no MIDI clock is coming in.

| Action | Result |
| --- | --- |
| Tap PLAY on the beat | Sets the tempo from the last 4 intervals |
| Wait 2 seconds or more, then tap PLAY once | Makes that moment beat 1. Lists and LFOs start over. The tempo does not change |
| Hold PLAY and turn SELECT | Changes the tempo in steps of 0.1 BPM |
| Hold PLAY and turn ALGORITHM | Changes the tempo in steps of 1 BPM |

When you hold PLAY long (longer than about 0.6 seconds), it does not count as a tap. While you hold it and turn, the tempo shows large.

![120.5 shows large where the knobs were, with the hints BPM, SELECT BY 0.1 and ALGORITHM BY 1 below](img/screen-tempo.png "Holding PLAY to set the tempo")

### MIDI clock

When MIDI clock comes in over USB (the same cable as the camera) or the TRS jack, it follows it automatically, with nothing to set up. Bluetooth is not used. It is following while a small `MIDI` shows before the tempo in the header.

The count of clocks sets the position of the beat as well as the tempo, so it does not drift over a long run. Lists of steps, LFOs and the effects that move with the tempo (STROBE, ROLL, STUTTER and so on) all ride on this beat.

| When | What happens |
| --- | --- |
| The sender sends Start | The next clock is beat 1. Lists and LFOs start over |
| You wait 2 seconds or more, then tap PLAY once on beat 1 | That moment is beat 1. Lists and LFOs start over. The tempo does not change |
| You keep tapping PLAY on the beat | The tempo does not change, and only the beat position moves to the nearest beat |
| You hold PLAY and turn SELECT or ALGORITHM | The tempo shows large but does not change. The hint below reads `BPM, BY MIDI CLOCK   PLAY TAPPED: BEAT 1` |
| The sender sends Stop | The picture does not stop |
| The clock stops coming | After about 0.5 seconds `MIDI` goes away, and it keeps running at the last tempo. You can change it by hand again |

- With gear that does not send Start, or when playback began in the middle of a song, set beat 1 with PLAY.
- If clock comes from both USB and the TRS jack, it follows only the one that came first.
- It does not react to MIDI other than clock and Start, such as notes.
- When you SAVE, the tempo of that moment goes into the slot.

---

## 13. Effects (FX)

Press **FX** to go to the FX page. It is a page you play with the black keys. The 3 on the left are the keys OP1 to OP3 (10. Trigger keys OP1 to OP3 (ENV)), and the rest are effects on the picture that goes to the camera. The effects apply in the same way whichever chain goes to the camera. Press FX again or **HOME** to go back.

> **About flashing light:** STROBE on the black keys makes the picture flash fast. Flashing pictures can affect people with photosensitive epilepsy, so tell the people watching and use it with care.

### Try it first

Start from where "Try it" in 10. Trigger keys OP1 to OP3 (ENV) left off, with OP1 attached to the radius of `sha`.

1. Press **HOME**, then **FX**.
2. Hold the 11th black key (GLITCH). It works only while you hold it.
3. While holding it, turn **K1**. The strength of the tearing changes.
4. While holding GLITCH, hold the 1st black key (OP1) too. The triangle grows. Below, you see the name OP1 and the attached knob, `SHA RADIUS`.
5. Let go, and go back with **HOME**.

![The FX page. Under a picture torn sideways with a grown white triangle are the header (o0, FX, HOLD A KEY, ALGORITHM CHOOSE, 120.5) and the chain, then 11 tall boxes laid out in 3, 2, 3, 2 and 1 like the black keys, with names that read from bottom to top. The boxes of OP1 and GLITCH are filled with amber, and the names of OP2 and OP3 are dim. The bottom line has OP1 in amber and SHA RADIUS](img/screen-fx.png "Holding GLITCH and OP1")

### The black keys

"Key" is the number of the black key (from the left). In the knob column, the value in ( ) is the first value. All of them work **only while you hold them** (knobs attached to OP1 to OP3 return over the DECAY time after you let go). You can hold any number at once. If you move to another page while holding one, it continues until you let go.

| Key | Name | What it does | Knobs: range (first value) |
| --- | --- | --- | --- |
| 1 to 3 | `OP1`, `OP2`, `OP3` | Moves the knobs and nodes you attached on the ENV page | None (change DECAY on the ENV page) |
| 4 | `BLACK` | Darkens. 100% is solid black | K1 AMOUNT 10 to 100% (100%) |
| 5 | `STROBE` | Flashes in time with the tempo. Each time, the first half is white (solid black if COLOR is BLACK) | K1 RATE 1/4, 1/8, 1/16, 1/32 (1/16), K2 COLOR WHITE, BLACK (WHITE) |
| 6 | `FREEZE` | Stops the picture that goes to the camera. Raise STOP IN, and it slows down to a stop | K1 STOP IN 0.00 to 4.00 seconds (0.00) |
| 7 | `REVERSE` | Makes the movement run backwards | K1 SPEED x1/2, x1, x2, x4 (x1) |
| 8 | `RUSH` | Makes movement (speeds, LFO, SEQ) faster | K1 SPEED x2 to x8 (x4) |
| 9 | `ROLL` | From where you pressed, jumps back to the same place at each beat division and repeats | K1 LENGTH 1/2, 1/4, 1/8, 1/16 (1/8) |
| 10 | `STUTTER` | A new picture only at each beat division, so it moves in jerks | K1 RATE 1/4, 1/8, 1/16, 1/32 (1/8) |
| 11 | `GLITCH` | Horizontal bands tear off and shift sideways. The bands change every 1/32 | K1 AMOUNT 1 to 100% (60%) |

- `BLACK`, `STROBE` and `GLITCH` are applied where the picture goes out. They leave no mark on a chain that uses its own frame from before (feedback).
- While you hold `BLACK`, `STROBE` has no effect.
- STOP IN of `FREEZE` is the time from the press to the stop. At 0.00 it stops at once. Raise it, and movement, lists of steps and LFOs slow down and stop in that time. Whether you let go part way or after it has stopped, it returns to the original speed at once.
- A picture stopped with `FREEZE` still takes BLACK, STROBE and GLITCH. While it is stopped, the buffer that goes to the camera is not drawn. While holding, you can change the chain, load a slot, or send another buffer to the camera. The new picture appears when you let go of FREEZE.
- During `FREEZE`, that buffer looks stopped on the FM-1 screen too. If you want to watch while you build, keep holding FREEZE, build in another buffer, send it to the camera with REC, then let go.
- `ROLL` is a beat repeat for pictures. Movement, lists of steps and LFOs go back to where they were when you pressed. Feedback trails and knobs you turned do not go back. When you let go, lists of steps and LFOs return to the beat position, and movement carries on from where it is.
- Time also keeps going in the background during `STUTTER`.
- `REVERSE` is not a recording played backwards. Speeds, LFO and SEQ run in reverse. So a chain that leaves its own trails (feedback) does not return to how it was.
- `REVERSE`, `RUSH` and `ROLL` act on the buffer that goes to the camera and on the buffers it reads from. When you let go of `RUSH` and `REVERSE`, LFO and SEQ return to the beat position.

### Knobs

| Action | Result |
| --- | --- |
| K1, K2 | Change the values of the effect you pressed (chose) last. Nothing for OP1 to OP3 |
| ALGORITHM, SELECT | Choose what the knobs change, without triggering it |

K3 and K4 do nothing. The knob values from `BLACK` to `GLITCH` are not kept in slots, and they return to the first values at power off. OP1 to OP3 assignments, TO and DECAY are saved in slots.

### Screen and camera

The screen on the FX page shows the picture that goes to the camera, effects included, even if you are working on another buffer. The box in the header, and the chain, are also those of the buffer that goes to the camera.

The header reads `HOLD A KEY   ALGORITHM CHOOSE`. Below the chain are 11 tall boxes, laid out like the black keys on the device (clusters of 3, 2, 3, 2 and 1 from the left). The names read from bottom to top. The position of a box is the position of the black key to press.

- A box filled with amber is in effect.
- A box with a white outline is the chosen one (pressed last, or chosen with ALGORITHM or SELECT). While in effect, it is filled with amber.

The one line under the boxes depends on what is chosen.

- For `BLACK` to `GLITCH`, the names and values of K1 and K2 are side by side, each with a bar below. At the right end is the effect name in amber.
- For `OP1` to `OP3`, the left end has the key name in amber, followed by the names of the attached knobs side by side. A knob name shows like `SHA RADIUS` (`ON/OFF` for a node on/off). Things outside the buffer that goes to the camera have the buffer name in front, like `o1`.
- As many as fit on one line are shown. When they do not all fit, the number left shows in grey, like `+4`.
- If nothing is attached, it reads `NOTHING YET` and `ENV GIVES IT A KNOB`. For OP1 to OP3 with nothing attached, the name in the box is dimmed.

On other pages, the effects also show on the screen if the buffer you work on goes to the camera. If you work on another buffer, you see the picture without them.

### Buttons on this page

| Action | Result |
| --- | --- |
| FX, HOME | Goes back to the knobs page |
| ENV, LFO, SEQ, GLO, SAVE | Goes to that page |
| PRESETS | Changes the buffer you work on and closes the page |
| REC | Sends the buffer you work on out to the camera |
| PLAY | Tempo (12. Tempo) |
| EDIT, OCT+, OCT−, SEL, ARP, K3, K4, white keys | Nothing |

---

## 14. Slots

There are 4 slots. One slot holds all of the following.

- The 4 chains (with knobs, lists of steps (on/off lists too), LFOs and ARP off)
- OP1 to OP3 assignments, TO and DECAY (TO and DECAY only for knobs that have a key)
- The buffer that goes to the camera
- The tempo

The undo history is not included.

Press **SAVE** or **GLO** to go to the slots page.

| Action | Result |
| --- | --- |
| ALGORITHM, SELECT, white keys 1 to 4 | Choose a slot |
| SAVE | Saves to the chosen slot and closes the page |
| OCT+ | Loads the chosen slot and closes the page |
| OCT− twice | Deletes the chosen slot. The page stays open |
| OCT+ on the `NEW` row (ALGORITHM, SELECT, white key 5) or on an empty slot | Starts over from the first chains |
| HOME | Closes without doing anything |
| ENV, LFO, SEQ, FX | Goes to that page |
| PRESETS | Changes the buffer you work on and closes the page |
| REC | Sends the buffer you work on out to the camera |
| GLO | Goes to page 2 (display and MASTER settings) |

![The slots page. 1 and 2 show the contents of their chains, osc, scr, noi, mod, sha, lu, lay, 3 and 4 show empty, and NEW is below them. Row 2 is amber and has the mark of the slot in use. The header shows SLOTS, OCT+ LOAD, SAVE, OCT- DELETE, GLO DISPLAY](img/screen-slots.png "The slots page")

On this page, the header shows `OCT+ LOAD   SAVE   OCT- DELETE   GLO DISPLAY` in place of the tempo. On the `NEW` row it reads `OCT+ START OVER   HOME CLOSE   GLO DISPLAY`, and on an empty slot `OCT+ START OVER   SAVE   GLO DISPLAY`. HOME closes the page from any row. On this page, holding EDIT and pressing OCT− or OCT+ does nothing (it neither loads nor deletes).

Each row shows the start of the chain that goes to the camera in that slot. The small mark at the left end is the slot in use.

- **There is no check before overwriting.** Press SAVE, and it saves to the chosen slot at once. When the page opens, the slot in use is chosen. Press SAVE twice from another page, and it overwrites that slot.
- **To delete, press OCT− twice.** The first press turns the row white, and the header reads `DELETE n?   OCT- AGAIN`. Press OCT− once more to delete. To cancel, press another button or choose another slot (an OCT+ or SAVE pressed then does not load or save).
- A deleted slot cannot be brought back. If you delete the slot in use, the current picture and chains stay.
- Loading leaves the tempo as it is now.
- After loading, the screen shows the buffer that goes to the camera.
- Just after loading, hold **EDIT** and press **OCT−** to go back to the patch from before. This works until you change something.
- At power on, the last slot you used is loaded, with its saved tempo. If you deleted it, the last used one of those that remain. If there is none, it starts with the first chains.
- The picture stops for a moment when you save or delete.

### Starting a new patch

Choose the `NEW` row at the bottom, or an empty (`empty`) slot, and press **OCT+**. All 4 buffers go back to their first chains, and o0 goes to the camera. OP1 to OP3 assignments are gone, and TO and DECAY go back to their first state.

- There is no check. If it was a mistake, hold **EDIT** and press **OCT−** right away to go back to the patch before. This works until you change something.
- The contents of the slots and the tempo do not change.
- No slot is then in use, so the next time you press SAVE, a free slot is chosen. If you started from an empty slot, it is that slot. If none is free, 1 is chosen, so take care not to overwrite it.

> **Note:** Slots are saved in the flash memory of the device, at 0xB7000 to 0xCFFFF. Another firmware may keep its own data in the same place, and saving here may overwrite it. Likewise, another firmware may overwrite the slots. There is no way to back up slots yet.

### Display and MASTER settings (page 2 of GLO)

Press **GLO** again on the slots page to go to the page where you choose what to show over the picture on the FM-1 screen, and whether to use MASTER. Press GLO once more to go back to the slots page.

| Knob | Name | What it does | First |
| --- | --- | --- | --- |
| K1 | `FPS` | Shows frames per second over the picture on the FM-1 screen. 3 settings: `OFF`, `SMALL`, `FULL` | `OFF` |
| K2 | `LOAD` | Shows the load of the 2 cores over the picture on the FM-1 screen. 3 settings: `OFF`, `SMALL`, `FULL` | `OFF` |
| K4 | `MASTER` | When `ON`, the MASTER knob changes the brightness of the picture sent out (11. Buffers and feedback) | `OFF` |

As with the knobs on other pages, the 3 sit at the K1, K2 and K4 positions on the screen, each with its setting and a bar. `FPS` and `LOAD` read `OFF`, `SMALL` or `FULL`, and the bar is empty, half or full. `MASTER` reads `ON` or `OFF`.

| Action | Result |
| --- | --- |
| K1, K2 | One click right goes to the next setting, one click left goes back |
| K4 | Turn right for on, left for off (one click switches) |
| GLO, SAVE | Goes back to the slots page (SAVE saves nothing here) |
| HOME | Closes |
| LFO, SEQ, ENV, FX | Goes to that page |
| PRESETS | Changes the buffer you work on and closes the page |

On this page, K3, ALGORITHM, SELECT, the white keys, EDIT, OCT+ and OCT− do nothing. The header reads `GLO SLOTS   HOME CLOSE`, with the tempo at the right end. The line above `FPS` and `LOAD` reads `ON THIS SCREEN ONLY`, and above `MASTER` it reads `BRIGHTNESS`.

What you choose stays after power off. It is not kept in slots, so loading and `NEW` do not change it.

![The header has the o0 tag, the DISPLAY tag, the hints GLO SLOTS and HOME CLOSE, and the tempo at the right end. In the line under the chain, ON THIS SCREEN ONLY is on the left and BRIGHTNESS on the right. Below, FPS and LOAD are on the left and MASTER is at the right end, all 3 OFF](img/screen-show.png "Page 2 of GLO")

### Reading FPS and LOAD

FPS and LOAD are laid over the picture on the FM-1 screen. They do not go into the camera picture. They update every 1 second. You set `FPS` and `LOAD` separately.

**`SMALL`** shows them small, in the corners.

- **FPS**: a small box in the top left corner reads, for example, `FPS 30`. It is the number of frames of picture made per second, rounded to a whole number, the same as `PICTURE` in `FULL`.
- **LOAD**: a small bar in the bottom left corner, with no number. It fills to the right, and the right end is 100%. It shows the busier of the 2 cores (the larger of the % of `CORE 1` and `CORE 2` below). It is white, and turns red from 95% up. When it stays red, the patch is about at the limit, and frames are likely being dropped (check with FPS). Remove some nodes.

![A small dark box in the top left corner of the picture reads FPS 30, and a small bar in the bottom left corner is white to a bit over the middle. Nothing covers the rest of the picture. The header shows o0, shape, and 120.5 at the right end](img/screen-small.png "Both FPS and LOAD at SMALL. The picture was taken in the simulator, and the numbers are examples")

**`FULL`** shows the details on dark bands: 1 line for FPS along the top edge of the picture, and 2 lines for LOAD along the bottom edge.

![On a dark band at the top edge of the picture is the line FPS, PICTURE 30.0, CAMERA 30.0. On a dark band at the bottom edge are the line CORE 1 59%, DRAW 13, JPEG 40, SCREEN 6, WAIT 2, and the line CORE 2 43%, DRAW 10, JPEG 33. The right end of the header reads 120.0](img/screen-load.png "Both FPS and LOAD at FULL. The picture was taken in the simulator, and the numbers are examples")

The **FPS** line has `FPS` at the left end, followed by these.

| Shown | Meaning |
| --- | --- |
| `PICTURE` | Frames of picture made per second. 30 is the most |
| `CAMERA` | Frames sent to the computer per second |
| `CAMERA OFF` | No app on the computer has the camera open |

**LOAD** takes 2 lines. The FM-1 has 2 processors (cores), and they share the work of drawing the picture and turning it into JPEG for the camera. Core 1 draws the picture line by line from the top and core 2 from the bottom, and they finish where they meet. For JPEG, they take turns line by line. All the numbers are shares (%) of 1 second.

| Shown | Meaning |
| --- | --- |
| % of `CORE 1`, `CORE 2` | Total of the numbers to the right of that core (without `WAIT`) |
| `DRAW` | Drawing the picture |
| `JPEG` | Conversion for the camera. Done only while an app has the camera open, so both are 0 when it is closed |
| `SCREEN` | Sending the picture and the controls to the FM-1 screen. Core 1 only |
| `WAIT` | Time core 1 waits for core 2 or for the screen |
| `CORE 2 OFF` | The second core is not in use |

Reading the buttons and knobs, and USB handling, are not counted.

---

## 15. Troubleshooting

### Common problems

| Problem | Cause and fix |
| --- | --- |
| The picture is grey with no colour | It is made only of nodes without colour. Raise the offset of `osc`, or add `col`, `colama` or `shift` (a newly added `osc` has offset 0) |
| Turning `hue` or `sat` changes nothing | They have no effect on a grey picture. Add colour first |
| The camera picture does not change | The buffer you work on is not going to the camera (the box in the header is not filled). Press REC |
| The picture is dark or black | If MASTER is on in page 2 of GLO and the MASTER knob is turned left, turn it right. If you are holding the `BLACK` key on the FX page (or the `STROBE` key with COLOR at BLACK), let go |
| Turning a knob changes nothing | Check whether a `+` is open, you are choosing a kind, you are on a GLO page, you are on the FX page (the knobs belong to the effects), the node is off (`OFF` or `OFF BY` in the header), or the source is o0 to o3 (no knobs) |
| Turning K1 to K4 changes something else | You are on the SEQ, LFO or ENV page. On the FX page, K1 and K2 change the values of `BLACK` to `GLITCH`, and in page 2 of GLO, K1, K2 and K4 change the settings of FPS, LOAD and MASTER. Go back with HOME |
| An unfamiliar page opened when I pressed ENV | It is the ENV page. Press ENV again or HOME to go back |
| A node comes and goes by itself | It has a list of steps on on/off (the sign: a pink mark in the chain although no knob has a list). On the SEQ page, turn ALGORITHM to `on/off`, and press OCT− until the list is gone. If a whole branch comes and goes, look on the node that takes the branch |
| I want to turn a node off | Press ARP briefly. The same brings it back |
| I switch with ARP, but it goes back when I let go | A press longer than 0.4 seconds switches only while held. Press briefly to keep it switched |
| Pressing ARP does not turn the node off | A source cannot be turned off (a branch source neither). It also does not work while a `+` is open, or on FX, slots and page 2 of GLO |
| A node is struck through, and I do not remember turning it off | Open `on/off` on the ENV page of that node (if the line runs through a whole branch, on the node at the right end of the line). If KEY is `OP1` to `OP3`, a key is attached to on/off, so remove it with OCT−. If it is `OFF`, you turned it off with ARP, so press ARP briefly to bring it back |
| Pressing OP1 to OP3 does not move a knob | They work only on the ENV and FX pages. On the FX page, choose the key and check the attached knobs (`NOTHING YET` means none) |
| MASTER has no effect | It is off at first. In page 2 of GLO, turn K4 (`MASTER`) right to turn it on. Even when on, if you check only on the FM-1 screen, a buffer that does not go to the camera stays bright (send it out with REC, or move with PRESETS to the buffer that goes out) |
| Pressing a white key does not add a node | On the SEQ page it is a step. On the ENV and FX pages it does nothing. Go back with HOME |
| OCT+ and OCT− do not add or remove nodes | On the SEQ page they set the length of the list. On the LFO page OCT− removes the LFO, and on the ENV page a key. On the FX page they do nothing. Go back with HOME |
| I cannot remove or move a node | The source at the head of the chain stays |
| The whole picture changes, not just the branch | Put the focus inside the branch (on its source or a node in it) and add there |
| Undo does not bring back knob values | Values you set by turning a knob cannot be undone (6. Build a chain) |
| The movement is jerky | Press GLO twice, and set `FPS` to `SMALL` to check (14. Slots). Below 30, the patch is too heavy. A red `LOAD` bar means the same. `FULL` shows what the time goes into. Remove some nodes |
| Beat 1 is off although I follow MIDI clock | With gear that does not send Start, or with playback from the middle of a song, beat 1 is unknown. Wait 2 seconds or more, then tap PLAY once on beat 1 (12. Tempo) |
| There is no sound | Lumagraft makes no sound |

### Messages

They show in the header for about 1 second (`DELETE n?   OCT- AGAIN` stays until you answer it). n is the slot number.

| Shown | Meaning |
| --- | --- |
| `FULL: 24 NODES` | The chain is full (up to 24) |
| `BRANCHES: 3 DEEP AT MOST` | Branches can nest up to 3 deep |
| `ANOTHER KIND OF NODE` | You cannot change to a kind from that group |
| `THE SOURCE STAYS` | You cannot do this to a source |
| `NO NODE HERE` | The focus is on a `+` |
| `NO KNOBS HERE` | o0 to o3 have no SEQ, LFO or ENV page |
| `NO KEY HERE` | You pressed OCT− on the ENV page, but no key is attached |
| `NO LFO HERE` | You pressed OCT− on the LFO page, but there is no LFO |
| `UNDO`, `UNDO LFO`, `UNDO ENV`, `UNDO SEQ` | One change was undone (the chain, an LFO, a key, the length of a list) |
| `NOTHING TO UNDO` | There is no change to undo |
| `REDO`, `REDO LFO`, `REDO ENV`, `REDO SEQ` | One change was redone |
| `NOTHING TO REDO` | There is no change to redo |
| `SAVED n` | Saved to slot n |
| `LOADED n  EDIT+OCT- GOES BACK` | Slot n was loaded. Hold EDIT and press OCT− to go back to the patch before |
| `NEW  EDIT+OCT- GOES BACK` | Back to the first chain. Hold EDIT and press OCT− to go back to the patch before |
| `BACK TO THE PATCH BEFORE` | Back to the patch from before loading or before NEW |
| `CHOOSE A SLOT FIRST` | On the `NEW` row you cannot save or delete |
| `PRESS IT AGAIN` | A slot was chosen and SAVE or OCT+ pressed at almost the same moment: nothing is saved or loaded yet |
| `DELETE n?   OCT- AGAIN` | Press OCT− once more to delete slot n |
| `DELETED n` | Slot n was deleted |
| `COULD NOT DELETE n` | It could not be deleted |
| `SLOT n IS EMPTY` | Slot n is empty, so there is nothing to delete |
| `SLOT n IS DAMAGED` | Slot n is damaged and cannot be read |
| `DAMAGED: n'S SAVE BEFORE` | The newest save was damaged, so the save before it was loaded |
| `COULD NOT SAVE n` | It could not be saved |
| `TOO MANY LISTS TO SAVE` | The patch is too large for a slot. Shorten the lists of steps |
| `TOO MANY LISTS TO LEAVE` | The current patch is too large to keep for undo, so it did not load or do NEW. Shorten the lists of steps |

### If it does not start

If the firmware crashes 2 times while starting, the FM-1 starts in **SAFE MODE**.

- USB works, so you can install again. The screen says `REINSTALL FROM THE WEB INSTALLER`: use the [install page](https://hacha.github.io/lumagraft/install/), as in 2. Install. If you build from the source, `./install.sh --no-build` works too.
- Press **PLAY** to try starting once more.

If it does not even reach SAFE MODE, you can write the stock firmware (M-VAVE's own) back (macOS, Linux). This needs a copy of the source with its submodules (2. Install).

1. Run the command below in the repository folder. It downloads what it needs and the M-VAVE stock firmware. On the way, it asks for the password of your computer.
2. When it says it is waiting, connect the FM-1 and turn it on while holding **REC**. This puts the chip into its own update mode.
3. Follow the instructions on the screen. Before writing, the current contents are saved to the computer.

```
base/bsp/tools/fm1_rescue.sh
```

These steps have not yet been checked on an FM-1 with Lumagraft installed. If the FM-1 runs, or is in SAFE MODE, use the steps below instead.

### Going back to the stock firmware

While the FM-1 runs, or is in SAFE MODE, you can do this from the install page.

1. Download M-VAVE's `FM-1.fwsc` from [www.m-vave.com/download](https://www.m-vave.com/download).
2. Open the [install page](https://hacha.github.io/lumagraft/install/) in Chrome or Edge. Under **Back to the stock firmware**, choose that file.
3. Connect the FM-1 by USB and press **Install the stock firmware**. Confirm, as in 2. Install.

What Lumagraft saved may be lost. This has not been tried yet on an FM-1 with Lumagraft.
