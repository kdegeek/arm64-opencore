#pragma once

// What differs from one Adreno to the next, as data the engine reads while it records, not as constants it was compiled
// with: GMEM size, the CCU split, the bins' limits and granules, the instruction cache, the magic registers. The numbers
// of every A6xx part come from Mesa's own device table (tools/mk-chips.py makes chip_table.hpp from it); a6xx.hpp's
// constants are the A635's and a static_assert below ties the two.
//
// A7xx, as far as it goes (the engine still refuses one: `known` below): a7xx.hpp has its registers (Mesa's, with
// where the ones that moved went: a7xx::address), and the recording's words reach the GPU through them -- the draw-state
// groups (render.cpp's groupWords) and the command stream (command.cpp's submit) are retargeted by pm4::retarget when
// the chip's generation is 7, the A6xx's stream untouched. Not there: the packets whose payloads hold a register
// (CP_COND_WRITE5's and CP_REG_TO_MEM's in the binning pass), the bin control without BUFFERS_LOCATION, RB_CCU_CNTL
// and RB_CCU_CNTL2, CP_THREAD_CONTROL, the per-chip magic registers of turnip's a7xx tables, vpc_attr_buf, CP_EVENT_WRITE7
// and the A7xx's own CP init. None of it has run on a phone with an Adreno 740.
//
// What a profile cannot carry is a generation with other registers: an A7xx (the Adreno 740) needs its own register
// header and emitters, and `find` answers nothing for one, so the phone draws in software, as before. For an A6xx part
// the registers are a6xx.hpp's; the parts of generations 1 and 2 (A605 to A612) have fewer features than the tests
// exercise, so a row is `verified` only when a phone has run it: an unverified row is refused unless the caller says
// arcturus_engine_allow_unverified_chips() (boot argument metal_chip_try=1 in the plug-in).

#include <atomic>
#include <cstdint>

#include "chip_profile.hpp"
#include "chip_table.hpp"

namespace arcturus::engine {
namespace chips {

inline constexpr const ChipProfile* findRow(uint32_t chipId) {
    for (const ChipProfile& p : kGenerated) {
        if (p.chipId == chipId || ((p.chipId & 0xff) == 0xff && (p.chipId & ~0xffu) == (chipId & ~0xffu))) return &p;
    }
    return nullptr;
}

inline constexpr const ChipProfile& rowA635() { return *findRow(a6xx::kChipId); }

// the generated row for the A635 against a6xx.hpp's constants: the two sources of the same facts agree
static_assert(rowA635().numCcu == a6xx::kNumCcu && rowA635().sysmemPerCcuColorCache == a6xx::kSysmemPerCcuColorCacheSize &&
                  rowA635().gmemCcuColorCacheFraction == a6xx::kGmemCcuColorCacheFraction && rowA635().tileAlignW == a6xx::kTileAlignW &&
                  rowA635().tileAlignH == a6xx::kTileAlignH && rowA635().tileMaxW == a6xx::kTileMaxW && rowA635().tileMaxH == a6xx::kTileMaxH &&
                  rowA635().gmemAlignW == a6xx::kGmemAlignW && rowA635().gmemAlignH == a6xx::kGmemAlignH &&
                  rowA635().hasGmemFastClear == a6xx::kHasGmemFastClear && rowA635().concurrentResolve == a6xx::kConcurrentResolve &&
                  rowA635().instrCacheSize == a6xx::kInstrCacheSize && rowA635().fibersPerSp == a6xx::kFibersPerSp &&
                  rowA635().numSpCores == a6xx::kNumSpCores && rowA635().threadsizeBase == a6xx::kThreadsizeBase &&
                  rowA635().magic.pcPowerCntl == a6xx::kMagicPcPowerCntl && rowA635().magic.tpl1DbgEcoCntl == a6xx::kMagicTpl1DbgEcoCntl &&
                  rowA635().magic.rbDbgEcoCntl == a6xx::kMagicRbDbgEcoCntl && rowA635().magic.vpcDbgEcoCntl == a6xx::kMagicVpcDbgEcoCntl &&
                  rowA635().magic.spChickenBits == a6xx::kMagicSpChickenBits && rowA635().magic.ucheClientPf == a6xx::kMagicUcheClientPf &&
                  rowA635().magic.spDbgEcoCntl == a6xx::kMagicSpDbgEcoCntl && rowA635().magic.pcModeCntl == a6xx::kMagicPcModeCntl &&
                  rowA635().magic.ucheUnknown0e12 == a6xx::kMagicUcheUnknown0E12 && rowA635().verified,
              "chip_table.hpp's A635 is a6xx.hpp's");

// the table's row for a chip id with the GMEM the kernel gave (0: the table's, which has none for most), or nullptr
inline const ChipProfile* find(uint32_t chipId) {
    if (chipId == 0) chipId = a6xx::kChipId;
    return findRow(chipId);
}

// Whether the engine can record for a generation: it has that generation's registers and the emitters that write them.
// This is the one line a port of a new generation changes, and only once its emitters have drawn on a phone of that
// generation: the A7xx has registers (a7xx.hpp) and a retargeting layer, but not the emitters the header above lists.
inline constexpr bool generationRecordable(uint32_t generation) { return generation == 6; }

// Why a chip is taken or refused, so that someone adapting another Adreno sees what is left, not only "no".
enum class Status {
    Ready,          // a row for it, its generation can be recorded, and a phone ran it (or the caller allows rows nobody ran)
    NeedsPhoneRun,  // a row and a generation that can be recorded, but no phone has run it: arcturus_engine_allow_unverified_chips
    NoEmitters,     // a row, but its generation has no emitters in this build (the A7xx): allowing unverified rows does not help
    NoRow,          // no row in chip_table.hpp: tools/mk-chips.py makes it from Mesa's table
};

inline std::atomic<bool>& unverifiedAllowed() {
    static std::atomic<bool> allowed{false};
    return allowed;
}
inline Status status(uint32_t chipId) {
    const ChipProfile* p = find(chipId);
    if (p == nullptr) return Status::NoRow;
    if (!generationRecordable(p->generation)) return Status::NoEmitters;
    if (!p->verified && !unverifiedAllowed().load(std::memory_order_relaxed)) return Status::NeedsPhoneRun;
    return Status::Ready;
}
inline const char* statusText(Status s) {
    switch (s) {
    case Status::Ready: return "ready: a row for it, and its generation can be recorded";
    case Status::NeedsPhoneRun: return "a row for it, but no phone has run it (metal_chip_try=1 tries it)";
    case Status::NoEmitters: return "a row for it, but its generation has no emitters in this build (chip.hpp says what is missing)";
    case Status::NoRow: return "no row for it in chip_table.hpp (tools/mk-chips.py makes one from Mesa's table)";
    }
    return "";
}
// A chip is known when it is Ready.
inline bool known(uint32_t chipId) { return status(chipId) == Status::Ready; }

// the chip the engine records for: the A635's with its 512 KiB of GMEM until a device selects another
inline ChipProfile& liveProfile() {
    static ChipProfile live = [] {
        ChipProfile p = rowA635();
        p.gmemBytes = a6xx::kGmemBytes;
        return p;
    }();
    return live;
}
inline std::atomic<const ChipProfile*>& activeSlot() {
    static std::atomic<const ChipProfile*> slot{&liveProfile()};
    return slot;
}

// make a device's chip the one recorded for: the row for its id, GMEM bytes from the kernel's answer (0: the table's, or
// the A635's 512 KiB if it has none). False: no row, or one nobody ran and the caller has not allowed.
inline bool isA7xx(uint32_t chipId) {
    const ChipProfile* p = find(chipId);
    return p != nullptr && p->generation == 7;
}

inline bool select(uint32_t chipId, uint64_t kernelGmemBytes = 0) {
    if (!known(chipId)) return false;
    ChipProfile p = *find(chipId);
    if (kernelGmemBytes != 0) p.gmemBytes = uint32_t(kernelGmemBytes);
    if (p.gmemBytes == 0) p.gmemBytes = a6xx::kGmemBytes;
    liveProfile() = p;
    activeSlot().store(&liveProfile(), std::memory_order_release);
    return true;
}

}  // namespace chips

// the chip the engine records for
inline const ChipProfile& chip() { return *chips::activeSlot().load(std::memory_order_acquire); }

}  // namespace arcturus::engine
