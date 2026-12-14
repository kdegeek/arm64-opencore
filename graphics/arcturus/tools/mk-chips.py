#!/usr/bin/env python3
"""Makes include/arcturus-engine/chip_table.hpp: a row of ChipProfile for every Adreno A6xx and A7xx part Mesa's device table knows,
from the freedreno_devices.h its build made (src/freedreno/common/ in the build directory; Mesa 25.0.7 is what the
engine's compiler is built from). Numbers are read, never typed.

    tools/mk-chips.py FREEDRENO_DEVICES_H > include/arcturus-engine/chip_table.hpp

Rows other than the A635's (the one a phone has run) are `verified = false`: the engine refuses them unless
arcturus_engine_allow_unverified_chips() was asked for (boot argument metal_chip_try=1). The GMEM size is not in Mesa's
table (the kernel says it): 0 there, and the device fills it in from the kernel's answer."""
import re
import sys
from pathlib import Path

FRACTION = {0: 1, 1: 2, 2: 4, 3: 8}      # CCUColorCacheFraction: FULL, HALF, QUARTER, EIGHTH, as the divisor
MAGIC = ['PC_POWER_CNTL', 'TPL1_DBG_ECO_CNTL', 'GRAS_DBG_ECO_CNTL', 'SP_CHICKEN_BITS', 'UCHE_CLIENT_PF', 'PC_MODE_CNTL',
         'SP_DBG_ECO_CNTL', 'RB_DBG_ECO_CNTL', 'HLSQ_DBG_ECO_CNTL', 'RB_UNKNOWN_8E01', 'VPC_DBG_ECO_CNTL', 'UCHE_UNKNOWN_0E12']
VERIFIED = {0x06030500}


def field(body: str, name: str, default=None):
    m = re.search(r'\.' + name + r'=(-?\d+|True|False)[,}]', body)
    if not m:
        return default
    return {'True': 1, 'False': 0}.get(m.group(1)) if m.group(1) in ('True', 'False') else int(m.group(1))


def main() -> None:
    text = Path(sys.argv[1]).read_text()
    infos = {int(n): body for n, body in re.findall(r'static const struct fd_dev_info __info(\d+) = (\{.*\});', text)}
    recs = re.findall(r'\{ \{(\d+), (0x[0-9a-f]+)\}, "([^"]*)", &__info(\d+) \}', text)
    rows = {}
    for gpu_id, chip_id, name, info in recs:
        body = infos[int(info)]
        if field(body, 'chip') not in (6, 7):
            continue
        key = int(chip_id, 16) & 0xffffffff
        speedbin_wildcard = (int(chip_id, 16) >> 32) == 0xffff or int(chip_id, 16) < 1 << 32
        if key not in rows or speedbin_wildcard:
            rows[key] = (name, int(info), field(body, 'chip'))
    out = ['// made by tools/mk-chips.py from Mesa\'s freedreno_devices.h: do not edit',
           '#pragma once', '', '#include "chip_profile.hpp"', '', 'namespace arcturus::engine::chips {', '',
           '// (a chip id whose low byte is 0xff is any patch level of its core, major and minor, as in Mesa)',
           'inline constexpr ChipProfile kGenerated[] = {']
    for key in sorted(rows):
        name, info, generation = rows[key]
        b = infos[info]
        magic = ', '.join('0x%x' % field(b, n, 0) for n in MAGIC)
        fraction = FRACTION[field(b, 'gmem_ccu_color_cache_fraction', 2)]
        out.append(
            '    {0x%08x, "%s", %d, 0, %d, %d, %d, %d, %d, %d, %d, %d, %d, %s, %s,\n'
            '     %d, %d, %d, %d, %s, %s,\n     {%s}},' % (
                key, name, generation, field(b, 'num_ccu'), field(b, 'sysmem_per_ccu_color_cache_size', 0x10000), fraction,
                field(b, 'tile_align_w'), field(b, 'tile_align_h'), field(b, 'tile_max_w'), field(b, 'tile_max_h'),
                field(b, 'gmem_align_w'), field(b, 'gmem_align_h'),
                'true' if field(b, 'has_gmem_fast_clear', 0) else 'false', 'true' if key in VERIFIED else 'false',
                field(b, 'num_sp_cores'), field(b, 'fibers_per_sp'), field(b, 'instr_cache_size', 127), field(b, 'threadsize_base'),
                'true' if field(b, 'concurrent_resolve', 0) else 'false', 'true' if field(b, 'supports_double_threadsize', 0) else 'false',
                magic))
    out += ['};', '', '}  // namespace arcturus::engine::chips', '']
    sys.stdout.write('\n'.join(out))


if __name__ == '__main__':
    main()
