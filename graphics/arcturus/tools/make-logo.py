#!/usr/bin/env python3
"""Draws the Arcturus Engine's mark and its wide logo (assets/logo.svg, assets/logo-wide.svg) from code.

  tools/make-logo.py OUTDIR            write logo.svg and logo-wide.svg into OUTDIR

The mark: Arcturus is a star, so a ring with rays; the letter A is two strokes meeting at a point, like the
corner of a triangle, which is what a GPU draws; and where the A's bar would be there is one amber dot, the star.
Nothing in it is anyone's artwork. The colours are those of assets/banner.svg: navy ground, amber, white.
"""
import math
import sys
from pathlib import Path

GROUND = '#050811'
AMBER = '#f59e0b'
INK = '#f8fafc'
DIM = '#94a3b8'
FONT = "'Avenir Next', 'Helvetica Neue', Helvetica, Arial, sans-serif"


def mark(cx, cy, scale=1.0):
    """the mark in a box of 512 units, centred on (cx, cy), scaled"""
    g = [f'<g transform="translate({cx},{cy}) scale({scale}) translate(-256,-256)" fill="none" stroke-linecap="round" stroke-linejoin="round">']
    g.append(f'<circle cx="256" cy="256" r="150" stroke="{AMBER}" stroke-width="7"/>')
    for k in range(12):
        ang = math.radians(k * 30 - 90)
        long = k % 3 == 0
        r0, r1 = 172, 172 + (46 if long else 18)
        g.append(f'<line x1="{256 + r0 * math.cos(ang):.1f}" y1="{256 + r0 * math.sin(ang):.1f}" '
                 f'x2="{256 + r1 * math.cos(ang):.1f}" y2="{256 + r1 * math.sin(ang):.1f}" '
                 f'stroke="{AMBER if long else DIM}" stroke-width="{7 if long else 5}"/>')
    g.append(f'<path d="M168,344 L256,160 L344,344" stroke="{INK}" stroke-width="16"/>')
    g.append(f'<circle cx="256" cy="298" r="17" fill="{AMBER}" stroke="none"/>')
    g.append('</g>')
    return ''.join(g)


def tile():
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 512 512" role="img" aria-label="Arcturus Engine">'
            f'<rect width="512" height="512" rx="96" fill="{GROUND}"/>' + mark(256, 256, 0.92) + '</svg>')


def wide():
    w, h = 900, 300
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" aria-label="Arcturus Engine">'
            f'<rect width="{w}" height="{h}" fill="{GROUND}"/>' + mark(190, 150, 0.46) +
            f'<g font-family="{FONT}" fill="{INK}">'
            f'<text x="350" y="172" font-size="104" font-weight="300" letter-spacing="6">arcturus</text>'
            f'<text x="356" y="222" font-size="30" letter-spacing="14" fill="{AMBER}">engine</text></g>'
            f'<line x1="356" y1="246" x2="{w - 60}" y2="246" stroke="{DIM}" stroke-width="1" opacity="0.5"/>'
            f'<text x="{w - 60}" y="274" font-family="{FONT}" font-size="15" letter-spacing="4" fill="{DIM}" text-anchor="end">'
            'AIR  /  NIR  /  ir3  /  PM4</text></svg>')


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
