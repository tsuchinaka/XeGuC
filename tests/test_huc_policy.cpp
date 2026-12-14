#include "../src/kern_huc_policy.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace XEGUCHuc;

static void put32(std::vector<uint8_t> &b, size_t off, uint32_t v) {
	memcpy(b.data() + off, &v, 4);
}

// Minimal legacy CSS image: type 6, vendor 0x8086, header identity
// (hdw - key - mod - ex) * 4 == 0x80 with a 256 B RSA key.
static std::vector<uint8_t> makeCss(uint32_t imgLen, uint32_t sdw) {
	std::vector<uint8_t> b(imgLen, 0);
	put32(b, 0x00, 6);
	put32(b, 0x04, 96);       // hdw
	put32(b, 0x10, 0x8086);
	put32(b, 0x18, sdw);
	put32(b, 0x1C, 64);       // key dw -> 256 B
	put32(b, 0x20, 0);        // mod
	put32(b, 0x24, 0);        // ex
	put32(b, 0x40, 0x00070903U); // version 7.9.3-style word
	return b;
}

int main() {
	// Valid image: dma = 0x80 + (0x100 - 96) * 4 = 0x80 + 640 = 768.
	auto good = makeCss(24576, 0x100);
	CssInfo info = parseCss(good.data(), good.size());
	assert(info.ok);
	assert(info.dmaSize == 768);
	assert(info.rsaOffset == 768);
	assert(info.version == 0x00070903U);

	// Truncated / undersized images rejected.
	assert(!parseCss(nullptr, 0).ok);
	assert(!parseCss(good.data(), 0x40).ok);
	assert(!parseCss(good.data(), 512).ok);  // dma+rsa (1024) beyond len

	// Wrong type / vendor rejected.
	auto badType = good;
	put32(badType, 0, 5);
	assert(!parseCss(badType.data(), badType.size()).ok);
	auto badVendor = good;
	put32(badVendor, 0x10, 0x1234);
	assert(!parseCss(badVendor.data(), badVendor.size()).ok);

	// Wrong RSA key size rejected (must be exactly 256 B).
	auto badKey = makeCss(24576, 0x100);
	put32(badKey, 0x1C, 32);   // 128 B key; also breaks header identity
	assert(!parseCss(badKey.data(), badKey.size()).ok);

	// Header identity broken rejected.
	auto badIdent = good;
	put32(badIdent, 0x20, 4);  // mod != 0 breaks (hdw-key-mod-ex)*4 == 0x80
	assert(!parseCss(badIdent.data(), badIdent.size()).ok);

	// sdw <= hdw rejected.
	auto badSize = makeCss(24576, 96);
	assert(!parseCss(badSize.data(), badSize.size()).ok);

	// Auth request: action word + GGTT offset of the RSA data.
	uint32_t req[2] {};
	buildAuthRequest(0x100000ULL + 768, req);
	assert(req[0] == 0x4000U);
	assert(req[1] == 0x100000U + 768U);

	// Authenticated-state decoding: only bit 0 of 0xC1DC counts.
	assert(authenticated(0x00000001U));
	assert(authenticated(0x00000003U));
	assert(!authenticated(0x00000000U));
	assert(!authenticated(0x00000080U));  // pre-Gen11 HUC_STATUS2 bit 7 must not count
	assert(!authenticated(0xFFFFFFFEU));

	// DMA_GUC_WOPCM_OFFSET must be locked with HUC_LOADING_AGENT_GUC (bit 1)
	// plus GUC_WOPCM_OFFSET_VALID (bit 0), as i915's uc_init_wopcm() does.
	assert(kDmaGucWopcmOffsetReg == 0xC340U);
	assert(kHucLoadingAgentGuc == 0x2U);
	assert(wopcmOffsetValue(0x100000U) == 0x100003U);
	assert((wopcmOffsetValue(0x100000U) & kGucWopcmOffsetValid) != 0);
	assert((wopcmOffsetValue(0x100000U) & kHucLoadingAgentGuc) != 0);

	printf("PASS test_huc_policy: CSS validation, auth request, status decode, WOPCM agent\n");
	return 0;
}
