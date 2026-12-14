#include "../src/kern_gt_wa_policy.hpp"
#include <cassert>
#include <cstdio>
#include <unordered_map>

namespace {
struct FakeMmio {
    std::unordered_map<uint32_t, uint32_t> regs;
    uint32_t dfrSlices[3] {0x000001FFU, 0x000001FFU, 0x000001FFU};

    uint32_t read(uint32_t reg) const {
        if (reg == XEGUCGtWa::DFRRatioChicken) {
            auto it = regs.find(XEGUCGtWa::MCRSelector);
            const uint32_t sel = it == regs.end() ? 0U : it->second;
            if (sel & XEGUCGtWa::MCRMulticast) return 0U;
            const uint32_t ss = (sel & XEGUCGtWa::MCRSubsliceMask) >> 24U;
            return ss < 3U ? dfrSlices[ss] : UINT32_MAX;
        }
        auto it = regs.find(reg);
        return it == regs.end() ? 0U : it->second;
    }

    void write(uint32_t reg, uint32_t val) {
        if (reg == XEGUCGtWa::DFRRatioChicken) {
            const uint32_t sel = regs[XEGUCGtWa::MCRSelector];
            if (sel & XEGUCGtWa::MCRMulticast) {
                for (uint32_t &v : dfrSlices) v = val;
            } else {
                const uint32_t ss = (sel & XEGUCGtWa::MCRSubsliceMask) >> 24U;
                if (ss < 3U) dfrSlices[ss] = val;
            }
            return;
        }
        regs[reg] = val;
    }
};
} // namespace

int main() {
    FakeMmio io;
    io.regs[XEGUCGtWa::MCRSelector] = 0x80000000U;
    io.regs[XEGUCGtWa::SubsliceFuse] = 0x7U;
    io.regs[XEGUCGtWa::VDBox0CgCtl] = 0x10U;

    const auto st = XEGUCGtWa::applyAll(io, true, true, true);
    assert(st.qualified && st.dfrOk && st.vdboxOk);
    assert(st.dfrVal == 0x000003FFU);
    assert(st.vdboxVal == 0x00400010U);
    for (uint32_t s : io.dfrSlices) assert(s == 0x000003FFU);
    assert(io.regs[XEGUCGtWa::MCRSelector] == 0x80000000U);
    assert(io.regs[XEGUCGtWa::CSDebugMode1] == 0x00030002U);
    assert(io.regs[XEGUCGtWa::RingPsmiCtl] == 0x10801080U);
    assert(io.regs[XEGUCGtWa::RowChicken2] == 0x41004100U);
    assert(io.regs[XEGUCGtWa::RowChicken4] == 0x02000200U);
    assert(io.regs[XEGUCGtWa::SamplerMode] == 0x80018001U);

    assert(XEGUCGtWa::readMCR(io, XEGUCGtWa::DFRRatioChicken) == 0x000003FFU);
    assert(io.regs[XEGUCGtWa::MCRSelector] == 0x80000000U);

    io.regs[XEGUCGtWa::MCRSelector] = UINT32_MAX;
    assert(!XEGUCGtWa::applyAll(io, true, true, true).qualified);
    assert(!XEGUCGtWa::isAllowedInEngineRegset(XEGUCGtWa::DFRRatioChicken));
    assert(!XEGUCGtWa::isAllowedInEngineRegset(XEGUCGtWa::VDBox0CgCtl));
    assert(!XEGUCGtWa::isAllowedInEngineRegset(0x1D3F10U));
    assert(XEGUCGtWa::isAllowedInEngineRegset(XEGUCGtWa::CSDebugMode1));

    std::puts("PASS test_gt_wa_policy: MCR DFR_DISABLE, VDBox0 clock gate, engine MCR WAs, fail-closed checks");
    return 0;
}
