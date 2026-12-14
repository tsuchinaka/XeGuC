// HuC bring-up policy for XeGuC (Gen12, legacy GuC-authenticated HuC):
// CSS validation of the HuC blob, AUTHENTICATE_HUC request construction,
// and authenticated-state decoding. Pure functions, host-testable.
//
// Constants verified against Linux v6.10 sources:
// - INTEL_GUC_ACTION_AUTHENTICATE_HUC = 0x4000
//   (drivers/gpu/drm/i915/gt/uc/abi/guc_actions_abi.h)
// - intel_huc_auth() sends {action, ggtt_offset(rsa_data)} via intel_guc_send
//   after both firmwares are uploaded (intel_huc.c); DMA upload uses
//   intel_uc_fw_upload(fw, 0, HUC_UKERNEL) — destination offset ignored by HW
//   (intel_huc_fw.c).
// - Gen11+ authenticated status: GEN11_HUC_KERNEL_LOAD_INFO (0xC1DC) bit 0
//   HUC_LOAD_SUCCESSFUL (gt/uc/intel_guc_reg.h, intel_huc_init_early).
//   The pre-Gen11 HUC_STATUS2 (0xD3B0) readback in G15Guc70Rps[5] is not the
//   Gen12 receipt.
#ifndef XEGUC_KERN_HUC_POLICY_HPP
#define XEGUC_KERN_HUC_POLICY_HPP

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace XEGUCHuc {

static constexpr uint32_t kAuthenticateHucAction = 0x4000U;
static constexpr uint32_t kHucLoadInfoReg        = 0xC1DCU;
static constexpr uint32_t kHucLoadSuccessful     = 1U << 0;
static constexpr uint32_t kDmaGucWopcmOffsetReg  = 0xC340U;
static constexpr uint32_t kGucWopcmOffsetValid   = 1U << 0;
static constexpr uint32_t kHucLoadingAgentGuc    = 1U << 1;  // DMA_GUC_WOPCM_OFFSET bit 1

struct CssInfo {
	bool ok {};
	uint32_t dmaSize {};    // header + ucode bytes (DMA_COPY_SIZE)
	uint32_t rsaOffset {};  // offset of RSA key within the image == dmaSize
	uint32_t version {};    // CSS version word (0x40)
};

inline uint32_t cssWord(const uint8_t *fw, size_t off) {
	uint32_t v {};
	memcpy(&v, fw + off, 4);
	return v;
}

// Mirrors the CSS sanity checks XeGuC already applies to the GuC blob
// (g15Guc70Swap): type 6, vendor 0x8086, header-size identity, 256 B RSA key,
// sane sizes. Legacy (non-GSC) HuC image layout.
inline CssInfo parseCss(const uint8_t *fw, size_t len) {
	CssInfo info {};
	if (!fw || len < 0x80) return info;
	if (cssWord(fw, 0) != 6 || cssWord(fw, 0x10) != 0x8086U) return info;
	const uint32_t hdw = cssWord(fw, 4), sdw = cssWord(fw, 0x18);
	const uint32_t key = cssWord(fw, 0x1C), mod = cssWord(fw, 0x20), ex = cssWord(fw, 0x24);
	if ((hdw - key - mod - ex) * 4U != 0x80U) return info;
	const uint32_t rsa = key * 4U;
	if (rsa != 0x100U || sdw <= hdw) return info;
	const uint32_t dma = 0x80U + (sdw - hdw) * 4U;
	if (dma & 3U || dma + rsa > len) return info;
	info.ok = true;
	info.dmaSize = dma;
	info.rsaOffset = dma;
	info.version = cssWord(fw, 0x40);
	return info;
}

// intel_guc_auth_huc argument: GGTT offset of the RSA data within the
// uploaded firmware buffer.
inline void buildAuthRequest(uint64_t rsaGgttOffset, uint32_t out[2]) {
	out[0] = kAuthenticateHucAction;
	out[1] = static_cast<uint32_t>(rsaGgttOffset);
}

inline bool authenticated(uint32_t loadInfo) {
	return (loadInfo & kHucLoadSuccessful) == kHucLoadSuccessful;
}

// DMA_GUC_WOPCM_OFFSET value for a GuC WOPCM base when HuC is loaded and
// authenticated by the GuC. i915's uc_init_wopcm() writes base |
// HUC_LOADING_AGENT_GUC | GUC_WOPCM_OFFSET_VALID (and later kernels always set
// the agent bit: the register is write-once, and locking it without the bit
// breaks later HuC firmware upload/auth). Apple's loadGuCBinary only writes
// base | GUC_WOPCM_OFFSET_VALID, which is why AUTHENTICATE_HUC fails with
// RESPONSE_FAILURE error 0x30B.
inline uint32_t wopcmOffsetValue(uint32_t gucWopcmBase) {
	return gucWopcmBase | kGucWopcmOffsetValid | kHucLoadingAgentGuc;
}

}  // namespace XEGUCHuc

#endif
