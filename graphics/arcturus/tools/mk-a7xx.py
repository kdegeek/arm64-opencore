#!/usr/bin/env python3
"""Makes include/arcturus-engine/a7xx.hpp: every register, field and enumerator of Mesa's a6xx.xml.h that is named A7XX_,
each as `inline constexpr uint32_t NAME = VALUE;` with the line it comes from.

    tools/mk-a7xx.py MESA_GEN_DIR > include/arcturus-engine/a7xx.hpp

MESA_GEN_DIR is the directory with a6xx.xml.h (build/src/freedreno/registers/adreno/ of a Mesa build). Registers that
exist on both generations with other fields are the A7XX_ ones here (REG_A7XX_RB_CCU_CNTL, REG_A7XX_RB_BIN_CONTROL...):
an A7xx records with those where a6xx.hpp has the A6XX_ ones. Nothing here is written by hand, and
`tools/check-a6xx.py MESA_GEN_DIR include/arcturus-engine/a7xx.hpp` checks every value against the headers again."""
import re
import sys
from pathlib import Path


def main() -> None:
    lines = (Path(sys.argv[1]) / 'a6xx.xml.h').read_text(errors='replace').split('\n')
    out = ['// made by tools/mk-a7xx.py from Mesa\'s a6xx.xml.h: do not edit',
           '#pragma once', '', '#include <cstdint>', '', 'namespace arcturus::engine::a7xx {', '']
    seen = set()
    in_enum = False
    for i, line in enumerate(lines, 1):
        m = re.match(r'#define\s+((?:REG_)?A7XX_\w+)\s+(0x[0-9a-fA-F]+|\d+)\s*$', line)
        if m and m.group(1) not in seen:
            seen.add(m.group(1))
            out.append(f'inline constexpr uint32_t {m.group(1)} = {m.group(2)};  // a6xx.xml.h:{i}')
            continue
        if re.match(r'enum\s+a7xx_\w+\s*\{', line):
            in_enum = True
            continue
        if in_enum:
            if line.startswith('}'):
                in_enum = False
                continue
            m = re.match(r'\s*(\w+)\s*=\s*(-?0x[0-9a-fA-F]+|-?\d+)\s*,?\s*$', line)
            if m and m.group(1) not in seen and not m.group(2).startswith('-'):
                seen.add(m.group(1))
                out.append(f'inline constexpr uint32_t {m.group(1)} = {m.group(2)};  // a6xx.xml.h:{i}')
    # the registers an A6xx names that an A7xx has elsewhere: Mesa's XML gives both REG_A6XX_X and REG_A7XX_X for them
    text = '\n'.join(lines)
    r6 = {m.group(1): int(m.group(2), 16) for m in re.finditer(r'#define REG_A6XX_(\w+)\s+(0x[0-9a-fA-F]+)\s*$', text, re.M)}
    r7 = {m.group(1): int(m.group(2), 16) for m in re.finditer(r'#define REG_A7XX_(\w+)\s+(0x[0-9a-fA-F]+)\s*$', text, re.M)}
    moved = sorted((r6[n], r7[n], n) for n in r7 if n in r6 and r6[n] != r7[n])
    out += ['', '// where an A7xx has what a6xx.hpp names at the first address: the second (Mesa names both REG_A6XX_X and REG_A7XX_X)',
            'struct Moved {',
            '    uint32_t from, to;',
            '};',
            'inline constexpr Moved kMoved[] = {']
    for a, b, n in moved:
        out.append(f'    {{0x{a:04x}, 0x{b:04x}}},  // {n}')
    out += ['};', '',
            '// the A7xx address of an A6xx register (itself when it did not move)',
            'inline constexpr uint32_t address(uint32_t a6xxRegister) {',
            '    switch (a6xxRegister) {']
    for a, b, n in moved:
        out.append(f'    case 0x{a:04x}: return 0x{b:04x};')
    out += ['    default: return a6xxRegister;', '    }', '}', '',
            '}  // namespace arcturus::engine::a7xx', '']
    sys.stdout.write('\n'.join(out))


if __name__ == '__main__':
    main()
