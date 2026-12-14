// make chips: every Adreno chip_table.hpp has a row for, and what the engine does with it today.
// For whoever adapts the engine to another Adreno: the rows that say "needs a phone run" want a phone of that chip,
// the ones that say "no emitters" want a generation ported (chip.hpp lists what is missing), and a chip with no row
// is added by tools/mk-chips.py from Mesa's table.
#include <cstdio>

#include "arcturus-engine/chip.hpp"

using namespace arcturus::engine;

int main() {
    std::printf("%-12s %-20s %-4s %-9s %s\n", "chip id", "name", "gen", "verified", "status");
    int ready = 0, needsPhone = 0, noEmitters = 0;
    for (const ChipProfile& p : chips::kGenerated) {
        const chips::Status s = chips::status(p.chipId);
        ready += s == chips::Status::Ready;
        needsPhone += s == chips::Status::NeedsPhoneRun;
        noEmitters += s == chips::Status::NoEmitters;
        std::printf("0x%08x   %-20s %-4u %-9s %s\n", p.chipId, p.name, p.generation, p.verified ? "yes" : "no", chips::statusText(s));
    }
    std::printf("\n%d ready, %d need a phone run (metal_chip_try=1 tries them), %d have no emitters in this build\n", ready, needsPhone,
                noEmitters);
    return 0;
}
