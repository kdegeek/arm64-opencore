#!/usr/bin/env python3
"""Draws the Arcturus Engine's mark and its wide logo (assets/logo.svg, assets/logo-wide.svg) from code.

  tools/make-logo.py OUTDIR            write logo.svg and logo-wide.svg into OUTDIR

The mark is a heavy letter A with one amber dot beside its apex: Arcturus is a star. Flat shapes, two colours
and white, nothing else. The PNGs next to the SVGs are the SVGs rendered by a browser (the type is the Mac's
Helvetica Neue and Menlo).
"""
import sys
from pathlib import Path

GROUND = '#0b0d12'
AMBER = '#f59e0b'
INK = '#f8fafc'
GREY = '#6b7280'
SANS = "'Helvetica Neue', Helvetica, Arial, sans-serif"
MONO = "Menlo, Monaco, monospace"

# the letter in a box of 400: outer outline, then the counter (even-odd), and the star
LETTER = 'M200,60 L340,340 L262,340 L240,292 L160,292 L138,340 L60,340 Z M200,160 L176,236 L224,236 Z'


def mark(x, y, scale):
    return (f'<g transform="translate({x},{y}) scale({scale})">'
            f'<path fill-rule="evenodd" fill="{INK}" d="{LETTER}"/><circle cx="318" cy="92" r="20" fill="{AMBER}"/></g>')


def tile():
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 400 400" role="img" aria-label="Arcturus Engine">'
            f'<rect width="400" height="400" rx="72" fill="{GROUND}"/>' + mark(0, 0, 1) + '</svg>')


def wide():
    w, h = 700, 240
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="Arcturus Engine">'
            f'<rect width="{w}" height="{h}" fill="{GROUND}"/>' + mark(10, 8, 0.56) +
            f'<text x="262" y="134" font-family="{SANS}" font-weight="700" font-size="100" letter-spacing="-2" fill="{INK}">arcturus</text>'
            f'<text x="268" y="180" font-family="{MONO}" font-size="30" letter-spacing="9" fill="{AMBER}">engine</text>'
            f'<text x="268" y="214" font-family="{MONO}" font-size="16" letter-spacing="2" fill="{GREY}">AIR  NIR  ir3  PM4</text></svg>')


def main(argv):
    if len(argv) != 1:
        print(__doc__)
        return 2
    out = Path(argv[0])
    out.mkdir(parents=True, exist_ok=True)
    (out / 'logo.svg').write_text(tile() + '\n')
    (out / 'logo-wide.svg').write_text(wide() + '\n')
    print(f'wrote {out}/logo.svg and logo-wide.svg')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
