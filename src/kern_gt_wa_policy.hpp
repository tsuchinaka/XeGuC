// Tiger Lake-U/H (Gen12.0) GT, Media VDBox0, and MCR-safe Engine Workaround policy
// for XeGuC: preserves Linux i915/xe WAs across GuC ADS setup, GDRST recovery,
// and S3/S0ix wake (Wa_14011059788 DFR_DISABLE 0x9550 MCR, Wa_14011060649
// VDBox0 0x1C3F10 bit 22, and MCR-steered 0xE4F4 / 0xE48C / 0xE18C + 0x20EC / 0x2050).
#ifndef XEGUC_KERN_GT_WA_POLICY_HPP
#define XEGUC_KERN_GT_WA_POLICY_HPP

#include <stdint.h>

namespace XEGUCGtWa {

static constexpr uint32_t MCRSelector        = 0x0FDCU;
static constexpr uint32_t MCRMulticast       = 0x80000000U;
static constexpr uint32_t MCRSliceMask       = 0x78000000U;
static constexpr uint32_t MCRSubsliceMask    = 0x07000000U;
static constexpr uint32_t SubsliceFuse       = 0x913CU;

static constexpr uint32_t DFRRatioChicken    = 0x9550U;
static constexpr uint32_t DFRDisableBit      = 1U << 9;

static constexpr uint32_t VDBox0CgCtl        = 0x1C3F10U;
static constexpr uint32_t IECPUnitClkGateDis = 1U << 22;

static constexpr uint32_t CSDebugMode1       = 0x20ECU;
static constexpr uint32_t RingPsmiCtl        = 0x2050U;
static constexpr uint32_t RowChicken2        = 0xE4F4U;
static constexpr uint32_t RowChicken4        = 0xE48CU;
static constexpr uint32_t SamplerMode        = 0xE18CU;

static constexpr uint32_t CSDebugMode1MaskVal = 0x00030002U;
static constexpr uint32_t RingPsmiCtlMaskVal  = 0x10801080U;
static constexpr uint32_t RowChicken2MaskVal  = 0x41004100U;
static constexpr uint32_t RowChicken4MaskVal  = 0x02000200U;
static constexpr uint32_t SamplerModeMaskVal  = 0x80018001U;

struct State {
    uint32_t dfrVal;
    uint32_t vdboxVal;
    uint32_t mcrSel;
    uint32_t dssFuse;
    bool qualified;
    bool dfrOk;
    bool vdboxOk;
};

inline uint32_t firstSubslice(uint32_t dssMask) {
    if (!dssMask || dssMask == UINT32_MAX) return 0U;
    return static_cast<uint32_t>(__builtin_ctz(dssMask)) & 7U;
}

// 0x9550 and 0x1C3F10 are GT-domain WAs (survive engine resets per Linux i915/xe);
// GuC 70 rejects non-engine GT registers in ads.reg_state_list with c000=800074ec.
inline constexpr bool isAllowedInEngineRegset(uint32_t reg) {
    return reg != DFRRatioChicken && reg != VDBox0CgCtl && reg != (VDBox0CgCtl + 0x10000U);
}

inline uint32_t mcrSteerReadSelector(uint32_t origSelector, uint32_t dssMask) {
    return (origSelector & ~(MCRMulticast | MCRSliceMask | MCRSubsliceMask)) |
           ((firstSubslice(dssMask) << 24U) & MCRSubsliceMask);
}

inline uint32_t mcrMulticastSelector(uint32_t origSelector) {
    return (origSelector & ~(MCRSliceMask | MCRSubsliceMask)) | MCRMulticast;
}

template<class IO>
inline uint32_t readMCR(IO &io, uint32_t reg) {
    const uint32_t origSel = io.read(MCRSelector);
    if (origSel == UINT32_MAX) return UINT32_MAX;
    const uint32_t dssMask = io.read(SubsliceFuse);
    io.write(MCRSelector, mcrSteerReadSelector(origSel, dssMask));
    (void)io.read(MCRSelector);
    const uint32_t val = io.read(reg);
    io.write(MCRSelector, origSel);
    (void)io.read(MCRSelector);
    return val;
}

template<class IO>
inline State applyAll(IO &io, bool applyDfr, bool applyVdbox, bool applyEngine) {
    State st {};
    const uint32_t origSel = io.read(MCRSelector);
    st.mcrSel = origSel;
    if (origSel == UINT32_MAX) return st;
    st.qualified = true;

    const uint32_t dssMask = io.read(SubsliceFuse);
    st.dssFuse = dssMask;
    const uint32_t readSel = mcrSteerReadSelector(origSel, dssMask);
    const uint32_t mcastSel = mcrMulticastSelector(origSel);

    if (applyDfr) {
        io.write(MCRSelector, readSel);
        (void)io.read(MCRSelector);
        const uint32_t cur = io.read(DFRRatioChicken);
        st.dfrVal = cur;
        if (cur != UINT32_MAX) {
            if ((cur & DFRDisableBit) != DFRDisableBit) {
                io.write(MCRSelector, mcastSel);
                (void)io.read(MCRSelector);
                io.write(DFRRatioChicken, cur | DFRDisableBit);
                (void)io.read(DFRRatioChicken);
                io.write(MCRSelector, readSel);
                (void)io.read(MCRSelector);
                st.dfrVal = io.read(DFRRatioChicken);
            }
            st.dfrOk = (st.dfrVal != UINT32_MAX) && ((st.dfrVal & DFRDisableBit) == DFRDisableBit);
        }
        io.write(MCRSelector, origSel);
        (void)io.read(MCRSelector);
    }

    if (applyVdbox) {
        const uint32_t cur = io.read(VDBox0CgCtl);
        st.vdboxVal = cur;
        if (cur != UINT32_MAX) {
            if ((cur & IECPUnitClkGateDis) != IECPUnitClkGateDis) {
                io.write(VDBox0CgCtl, cur | IECPUnitClkGateDis);
                (void)io.read(VDBox0CgCtl);
                st.vdboxVal = io.read(VDBox0CgCtl);
            }
            st.vdboxOk = (st.vdboxVal != UINT32_MAX) && ((st.vdboxVal & IECPUnitClkGateDis) == IECPUnitClkGateDis);
        }
    }

    if (applyEngine) {
        io.write(CSDebugMode1, CSDebugMode1MaskVal);
        io.write(RingPsmiCtl, RingPsmiCtlMaskVal);
        io.write(MCRSelector, mcastSel);
        (void)io.read(MCRSelector);
        io.write(RowChicken2, RowChicken2MaskVal);
        io.write(RowChicken4, RowChicken4MaskVal);
        io.write(SamplerMode, SamplerModeMaskVal);
        (void)io.read(SamplerMode);
        io.write(MCRSelector, origSel);
        (void)io.read(MCRSelector);
    }

    return st;
}

} // namespace XEGUCGtWa

#endif
