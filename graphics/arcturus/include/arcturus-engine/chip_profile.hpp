#pragma once

// What differs from one Adreno to the next, as data the engine reads while it records. See chip.hpp.

#include <cstdint>

#include "a6xx.hpp"

namespace arcturus::engine {

// the registers Mesa's table gives a part values for (fd6_emit_static_regs, "magic" in freedreno_devices.py)
struct ChipMagic {
    uint32_t pcPowerCntl, tpl1DbgEcoCntl, grasDbgEcoCntl, spChickenBits, ucheClientPf, pcModeCntl, spDbgEcoCntl,
        rbDbgEcoCntl, hlsqDbgEcoCntl, rbUnknown8e01, vpcDbgEcoCntl, ucheUnknown0e12;
};

struct ChipProfile {
    uint32_t chipId;                 // dt qcom,chipid without the speed bin; a low byte of 0xff is any patch level
    const char* name;
    uint32_t generation;             // 6 (a6xx.hpp's registers) or 7: an A7xx has other registers and no emitters here yet
    uint32_t gmemBytes;              // on-chip tile memory: the kernel says (kParamGmemSize), 0 in the generated table
    uint32_t numCcu;                 // colour compression units: each takes a cache of sysmemPerCcuColorCache
    uint32_t sysmemPerCcuColorCache;
    uint32_t gmemCcuColorCacheFraction;   // 1, 2, 4 or 8: the colour cache's share of its sysmem size kept in GMEM
    uint32_t tileAlignW, tileAlignH;      // a bin's size is a multiple of these
    uint32_t tileMaxW, tileMaxH;
    uint32_t gmemAlignW, gmemAlignH;      // the event blit's granule
    bool hasGmemFastClear;
    bool verified;                   // a phone ran it: false rows need arcturus_engine_allow_unverified_chips
    uint32_t numSpCores, fibersPerSp, instrCacheSize, threadsizeBase;
    bool concurrentResolve, supportsDoubleThreadsize;
    ChipMagic magic;

    constexpr uint32_t sysmemPerCcuDepthCache() const { return sysmemPerCcuColorCache; }   // (65536 for both on every A6xx)
    // where the colour cache starts in GMEM: the tiles own everything below it (turnip's tu6_emit_ccu_cntl, gmem)
    constexpr uint32_t ccuColorOffset() const {
        return gmemBytes - numCcu * sysmemPerCcuColorCache / gmemCcuColorCacheFraction;
    }
    // RB_CCU_CNTL's cache size field for that fraction
    constexpr a6xx::a6xx_ccu_cache_size ccuCacheSizeField() const {
        return gmemCcuColorCacheFraction == 1 ? a6xx::CCU_CACHE_SIZE_FULL : gmemCcuColorCacheFraction == 2 ? a6xx::CCU_CACHE_SIZE_HALF
               : gmemCcuColorCacheFraction == 4 ? a6xx::CCU_CACHE_SIZE_QUARTER : a6xx::CCU_CACHE_SIZE_EIGHTH;
    }
    constexpr uint32_t rbCcuCntlGmem() const {
        return (hasGmemFastClear ? 0u : a6xx::A6XX_RB_CCU_CNTL_GMEM_FAST_CLEAR_DISABLE) |
               a6xx::A6XX_RB_CCU_CNTL_COLOR_OFFSET_HI(ccuColorOffset() >> 21) | a6xx::A6XX_RB_CCU_CNTL_COLOR_CACHE_SIZE(ccuCacheSizeField()) |
               a6xx::A6XX_RB_CCU_CNTL_COLOR_OFFSET(ccuColorOffset() & 0x1fffff);
    }
    // RB_CCU_CNTL for rendering to memory: depth cache at 0, colour cache after it, both full size
    constexpr uint32_t rbCcuCntlSysmem() const {
        const uint32_t colorOffset = numCcu * sysmemPerCcuDepthCache();
        return (hasGmemFastClear ? 0u : a6xx::A6XX_RB_CCU_CNTL_GMEM_FAST_CLEAR_DISABLE) |
               (concurrentResolve ? a6xx::A6XX_RB_CCU_CNTL_CONCURRENT_RESOLVE : 0u) | a6xx::A6XX_RB_CCU_CNTL_DEPTH_OFFSET_HI(0) |
               a6xx::A6XX_RB_CCU_CNTL_COLOR_OFFSET_HI(colorOffset >> 21) | a6xx::A6XX_RB_CCU_CNTL_DEPTH_CACHE_SIZE(a6xx::CCU_CACHE_SIZE_FULL) |
               a6xx::A6XX_RB_CCU_CNTL_DEPTH_OFFSET(0) | a6xx::A6XX_RB_CCU_CNTL_COLOR_CACHE_SIZE(a6xx::CCU_CACHE_SIZE_FULL) |
               a6xx::A6XX_RB_CCU_CNTL_COLOR_OFFSET(colorOffset & 0x1fffff);
    }
    // the value fd6_emit_static_regs gives REG: a magic register's from this part's table, any other as given
    constexpr uint32_t staticValue(uint32_t reg, uint32_t given) const {
        switch (reg) {
        case a6xx::REG_A6XX_RB_DBG_ECO_CNTL: return magic.rbDbgEcoCntl;
        case a6xx::REG_A6XX_SP_DBG_ECO_CNTL: return magic.spDbgEcoCntl;
        case a6xx::REG_A6XX_TPL1_DBG_ECO_CNTL: return magic.tpl1DbgEcoCntl;
        case a6xx::REG_A6XX_VPC_DBG_ECO_CNTL: return magic.vpcDbgEcoCntl;
        case a6xx::REG_A6XX_GRAS_DBG_ECO_CNTL: return magic.grasDbgEcoCntl;
        case a6xx::REG_A6XX_HLSQ_DBG_ECO_CNTL: return magic.hlsqDbgEcoCntl;
        case a6xx::REG_A6XX_SP_CHICKEN_BITS: return magic.spChickenBits;
        case a6xx::REG_A6XX_UCHE_UNKNOWN_0E12: return magic.ucheUnknown0e12;
        case a6xx::REG_A6XX_UCHE_CLIENT_PF: return magic.ucheClientPf;
        case a6xx::REG_A6XX_RB_UNKNOWN_8E01: return magic.rbUnknown8e01;
        case a6xx::REG_A6XX_PC_MODE_CNTL: return magic.pcModeCntl;
        default: return given;
        }
    }
};

}  // namespace arcturus::engine
