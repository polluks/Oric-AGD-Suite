#!/usr/bin/env python3
"""Validate Oricutron screenshots for an Oric AGD tape.

Pass conditions:
- baseline (no tape, ~1s after boot) shows the Oric boot/text screen
- final game screenshot shows a HIRES screen (black/white, white-dominant)
  that is clearly different from the boot baseline.
"""
import glob, os, sys
from PIL import Image, ImageChops

DISPLAY_BOX = (80, 16, 560, 464)

def load(path):
    return Image.open(path).convert('RGB')

def color_stats(image, box=DISPLAY_BOX):
    crop = image.crop(box)
    colors = crop.getcolors(maxcolors=1 << 24) or []
    total = sum(n for n, _ in colors)
    black = sum(n for n, c in colors if c == (0, 0, 0))
    white = sum(n for n, c in colors if c == (255, 255, 255))
    other = total - black - white
    return total, black, white, other

def diff_fraction(a, b, box=DISPLAY_BOX):
    diff = ImageChops.difference(a.crop(box), b.crop(box))
    colors = diff.getcolors(maxcolors=1 << 24) or []
    total = diff.size[0] * diff.size[1]
    changed = sum(n for n, c in colors if c != (0, 0, 0))
    return changed / total

def main():
    if len(sys.argv) != 2:
        print('usage: check_screen.py <screenshot-dir>', file=sys.stderr)
        return 2
    d = sys.argv[1]
    baseline_path = os.path.join(d, 'baseline.bmp')
    shots = sorted(glob.glob(os.path.join(d, 'screenshot*.bmp')))
    if not shots:
        print('check: FAIL - no game screenshots found', file=sys.stderr)
        return 1
    if not os.path.exists(baseline_path):
        print('check: FAIL - baseline.bmp missing', file=sys.stderr)
        return 1

    baseline = load(baseline_path)
    shot = load(shots[-1])
    if baseline.size != (640, 480) or shot.size != (640, 480):
        print(f'check: FAIL - unexpected screenshot size {shot.size}', file=sys.stderr)
        return 1

    btotal, bblack, bwhite, bother = color_stats(baseline)
    total, black, white, other = color_stats(shot)
    diff = diff_fraction(baseline, shot)

    print(f'check: frame        {os.path.basename(shots[-1])}')
    print(f'check: baseline b/w {100*bblack/btotal:5.1f}% / {100*bwhite/btotal:5.1f}% other {100*bother/btotal:4.1f}%')
    print(f'check: game     b/w {100*black/total:5.1f}% / {100*white/total:5.1f}% other {100*other/total:4.1f}%')
    print(f'check: diff vs boot {100*diff:5.1f}%')

    problems = []
    # Baseline should look like Oric boot screen (mostly dark text mode)
    if bblack / btotal < 0.50:
        problems.append('baseline was not a boot screen (expected dark boot screen)')
    # Game should be HIRES: black/white only
    if other / total > 0.05:
        problems.append('game screen has too many non-black/white pixels (not HIRES)')
    # Game should be white-dominant (white ink/paper HIRES as configured)
    if white / total < 0.50:
        problems.append('game screen is not white-dominant HIRES')
    # Must have some drawn content
    if black / total < 0.005:
        problems.append('game screen has no visible content')
    # Must differ from boot baseline
    if diff < 0.10:
        problems.append('game screen looks like boot screen; tape did not load/run')

    if problems:
        print('check: FAIL')
        for p in problems:
            print(f'  - {p}')
        return 1

    print('check: PASS - game loaded and reached HIRES screen')
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
