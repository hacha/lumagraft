#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 hacha
"""The JPEG the USB camera gets (app/engine/jpeg.c), decoded by Pillow and compared with the picture it was made from.

    python3 tools/jpeg_check.py app/build/host      (./test.sh jpeg does this after app/tests/jpeg.txt)

For each picture jpeg-NAME.jpg (as sent) and jpeg-NAME.ppm (the same buffer, as the simulator decodes it): the bytes are
a whole frame (SOI, EOI, the restart interval and markers), it decodes completely, it is 320 x 180, it is close to the
PPM, and it matches better where it is than moved by 8 pixels. No reference pictures or sums are kept: the drawing uses
floats and may differ by a level from one compiler to another. Exit 1 on a failure."""
import math
import os
import sys

from PIL import Image, ImageChops, ImageFile, ImageStat

ImageFile.LOAD_TRUNCATED_IMAGES = False
W, H = 320, 180
MCU_ACROSS, MCU_ROWS = W // 16, (H + 15) // 16
BOTTOM = H - 4      # the last MCU row has 4 rows of the picture (2 of the buffer), the rest repeats the last one

# The limits, a picture: mean absolute error and PSNR (dB) of brightness (Y) and of colour (Cb and Cr together, at
# 160 x 90, as a 4:2:0 file has them), over the whole picture and over its bottom 4 rows. From what was measured
# (quality 75, clang on arm64, Pillow 12): each MAE 1.5 x the measured one (at least 0.3), each PSNR 3.5 dB under it
# (the same 1.5 x, as an RMS; 50 dB where nothing was off at all).
# solid is one colour, whose error is where its value falls between the quantiser's steps (another compiler's colour a
# level off would do the same): its limits are 1.5 x (and 3.5 dB under) the worst of 150 colours, Y 1.00 48.1 dB, C
# 1.50 44.2 dB. The bottom rows of stripes depend on where the stripes stand (they drift): a change to the script (its
# waits too) or to the quality may need new limits: run with --measure.
#          Y MAE  Y PSNR  C MAE  C PSNR | bottom: Y MAE  C MAE
LIMITS = {
    "first":  (2.40, 38.5, 2.70, 37.2, 2.10, 2.80),
    "solid":  (1.50, 44.6, 2.30, 40.7, 1.50, 2.30),
    "gray":   (1.90, 37.7, 0.30, 50.0, 1.70, 0.30),
    "hard":   (0.30, 44.3, 0.30, 50.0, 0.30, 0.30),
    "colour": (3.80, 34.5, 2.60, 38.1, 3.60, 3.00),
    "tiles":  (2.90, 37.6, 3.90, 31.5, 2.60, 3.30),
    "pixels": (5.50, 30.7, 6.30, 28.3, 5.10, 6.30),
    "stripes": (2.10, 39.5, 2.70, 37.6, 1.70, 2.80),
}
GRAY = ("gray", "hard")                   # no colour in these
DETAIL = ("first", "gray", "hard", "colour", "tiles", "pixels", "stripes")


def frame(data):
    """The bytes of one baseline frame with a restart marker between MCU rows: what is wrong, or None."""
    if data[:2] != b"\xff\xd8":
        return "no SOI"
    if data[-2:] != b"\xff\xd9":
        return "no EOI at the end"
    at, dri = 2, None
    while True:
        if at + 4 > len(data) or data[at] != 0xFF:
            return "no marker at byte %d" % at
        mark, size = data[at + 1], data[at + 2] << 8 | data[at + 3]
        if mark == 0xDD:
            dri = data[at + 4] << 8 | data[at + 5]
        at += 2 + size
        if mark == 0xDA:
            break
    if dri != MCU_ACROSS:
        return "restart interval %s, not %d" % (dri, MCU_ACROSS)
    rst = []
    while True:
        at = data.find(0xFF, at)
        mark = data[at + 1]
        if mark == 0xD9:
            break
        if 0xD0 <= mark <= 0xD7:
            rst.append(mark - 0xD0)
        elif mark != 0:
            return "marker FF%02X in the scan" % mark
        at += 2
    if at != len(data) - 2:
        return "EOI before the end"
    if rst != [i & 7 for i in range(MCU_ROWS - 1)]:
        return "restart markers %s" % rst
    return None


def planes(rgb):
    y, cb, cr = rgb.convert("YCbCr").split()
    return y, cb.reduce(2), cr.reduce(2)


def error(a, b):
    """MAE and MSE of two lists of planes of the same sizes."""
    n = mae = mse = 0.0
    for p, q in zip(a, b):
        s = ImageStat.Stat(ImageChops.difference(p, q))
        n += s.count[0]
        mae += s.sum[0]
        mse += s.sum2[0]
    return mae / n, mse / n


def psnr(mse):
    return 10.0 * math.log10(255.0 ** 2 / mse) if mse else 99.0


def measure(jpg, ppm):
    """(Y MAE, Y PSNR, C MAE, C PSNR, bottom Y MAE, bottom C MAE)"""
    a, b = planes(jpg), planes(ppm)
    y, c = error(a[:1], b[:1]), error(a[1:], b[1:])
    low = (0, BOTTOM, W, H)
    half = (0, BOTTOM // 2, W // 2, H // 2)
    ly = error([a[0].crop(low)], [b[0].crop(low)])
    lc = error([p.crop(half) for p in a[1:]], [p.crop(half) for p in b[1:]])
    return (y[0], psnr(y[1]), c[0], psnr(c[1]), ly[0], lc[0])


def shifted(jpg, ppm, limit):
    """The moves of 8 pixels at which the JPEG's brightness matches the PPM's as well as where it is, or better."""
    a, b = jpg.convert("L"), ppm.convert("L")

    def mae(p, q, dx, dy):               # p moved by (dx, dy) against q, where they overlap
        one = p.crop((max(dx, 0), max(dy, 0), W + min(dx, 0), H + min(dy, 0)))
        two = q.crop((max(-dx, 0), max(-dy, 0), W + min(-dx, 0), H + min(-dy, 0)))
        return error([one], [two])[0]

    here, bad, tried = mae(a, b, 0, 0), [], 0
    for dx, dy in ((8, 0), (-8, 0), (0, 8), (0, -8)):
        if mae(b, b, dx, dy) > 3.0 * limit + 3.0:    # (else the picture is too much the same moved to tell)
            tried += 1
            if mae(a, b, dx, dy) <= here:
                bad.append((dx, dy))
    return bad, tried


def check(directory, name, show):
    path = os.path.join(directory, "jpeg-%s.jpg" % name)
    with open(path, "rb") as f:
        data = f.read()
    wrong = frame(data)
    if wrong:
        return wrong
    jpg = Image.open(path)
    if jpg.format != "JPEG" or jpg.size != (W, H) or jpg.mode != "RGB":
        return "not a %d x %d colour JPEG: %s %s %s" % (W, H, jpg.format, jpg.size, jpg.mode)
    jpg.load()
    if name == "black":
        y, cb, cr = jpg.convert("YCbCr").getextrema()
        if y[1] > 2 or not (126 <= cb[0] and cb[1] <= 130 and 126 <= cr[0] and cr[1] <= 130):
            return "not black: Y up to %d, Cb %s, Cr %s" % (y[1], cb, cr)
        print("  ok    %-7s all black" % name)
        return None
    ppm = Image.open(os.path.join(directory, "jpeg-%s.ppm" % name))
    ppm.load()
    if ppm.size != (W, H):
        return "the PPM is %s" % (ppm.size,)
    # the picture itself is what it should be for the comparison to say something
    luma, cb, cr = ImageStat.Stat(ppm.convert("YCbCr")).stddev
    if name in DETAIL and luma < 20:
        return "the PPM has next to nothing in it (Y spread %.1f)" % luma
    if name in GRAY and max(cb, cr) > 1:
        return "the PPM has colour"
    if name not in GRAY and name != "solid" and max(cb, cr) < 10:
        return "the PPM has next to no colour"
    m = measure(jpg, ppm)
    bad, tried = shifted(jpg, ppm, LIMITS[name][0] if name in LIMITS else 0.0)
    if name in DETAIL and not tried:
        return "no move to try: not detail enough to tell whether it is in place"
    figures = "Y %5.2f %5.1f dB  C %5.2f %5.1f dB  bottom Y %5.2f C %5.2f" % m
    if show:
        print("  %-7s %s  (%d moves tried)" % (name, figures, tried))
        return None
    y_mae, y_db, c_mae, c_db, ly_mae, lc_mae = LIMITS[name]
    over = [what for what, is_over in (
        ("Y MAE > %.2f" % y_mae, m[0] > y_mae), ("Y PSNR < %.1f" % y_db, m[1] < y_db),
        ("C MAE > %.2f" % c_mae, m[2] > c_mae), ("C PSNR < %.1f" % c_db, m[3] < c_db),
        ("bottom Y MAE > %.2f" % ly_mae, m[4] > ly_mae), ("bottom C MAE > %.2f" % lc_mae, m[5] > lc_mae),
        ("matches as well moved by %s" % bad, bool(bad))) if is_over]
    if over:
        return "%s: %s" % (figures, ", ".join(over))
    print("  ok    %-7s %s" % (name, figures))
    return None


def main():
    args = [a for a in sys.argv[1:] if a != "--measure"]
    if len(args) != 1:
        sys.exit("usage: jpeg_check.py [--measure] DIR")
    show = "--measure" in sys.argv[1:]
    failed = 0
    for name in ("first", "solid", "gray", "hard", "colour", "tiles", "pixels", "stripes", "black"):
        try:
            wrong = check(args[0], name, show)
        except (OSError, ValueError, SyntaxError, IndexError) as e:    # (missing, or Pillow cannot read it)
            wrong = "%s: %s" % (type(e).__name__, e)
        if wrong:
            print("  FAIL  %-7s %s" % (name, wrong))
            failed += 1
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
