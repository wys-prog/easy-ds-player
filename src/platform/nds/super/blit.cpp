// Low level 15-bit row kernels for the Nintendo DS. GPLv3, part of EasyRPG Player port.
#include "blit.hpp"

#ifdef __NDS__
// ARM code in ITCM: 32 bit instructions with zero wait states, unlike Thumb/ARM from main RAM
#define HOT __attribute__((section(".itcm"), long_call, target("arm"), noinline, optimize("O3", "no-tree-loop-distribute-patterns")))
#else
#define HOT
#endif

namespace Blit {

namespace {
	using u32a = uint32_t __attribute__((may_alias));
}

HOT void Copy(uint16_t* dst, const uint16_t* src, int n) {
	// Word copies when both pointers share the same alignment
	if (((uintptr_t(dst) ^ uintptr_t(src)) & 2) == 0) {
		if (n > 0 && (uintptr_t(dst) & 2)) { *dst++ = *src++; --n; }
		auto* d = reinterpret_cast<u32a*>(dst);
		auto* s = reinterpret_cast<const u32a*>(src);
		for (; n >= 8; n -= 8) {
			uint32_t a = s[0], b = s[1], c = s[2], e = s[3];
			d[0] = a; d[1] = b; d[2] = c; d[3] = e;
			d += 4; s += 4;
		}
		dst = reinterpret_cast<uint16_t*>(d);
		src = reinterpret_cast<const uint16_t*>(s);
	}
	while (n-- > 0) *dst++ = *src++;
}

HOT void Fill(uint16_t* dst, uint16_t color, int n) {
	if (n > 0 && (uintptr_t(dst) & 2)) { *dst++ = color; --n; }
	auto* d = reinterpret_cast<u32a*>(dst);
	const uint32_t c = color | (uint32_t(color) << 16);
	for (; n >= 8; n -= 8) {
		d[0] = c; d[1] = c; d[2] = c; d[3] = c;
		d += 4;
	}
	dst = reinterpret_cast<uint16_t*>(d);
	while (n-- > 0) *dst++ = color;
}

HOT void Keyed(uint16_t* dst, const uint16_t* src, int n) {
	for (int i = 0; i < n; ++i) {
		const uint16_t c = src[i];
		if (c & kOpaque) dst[i] = c;
	}
}

HOT void Alpha(uint16_t* dst, const uint16_t* src, int n, int alpha) {
	// Spread the pixel to 00000gggggg00000 0bbbbb00000rrrrr so one multiply does all 3 channels
	constexpr uint32_t mask = 0x03E07C1F;
	for (int i = 0; i < n; ++i) {
		const uint32_t s = src[i];
		if (!(s & kOpaque)) continue;
		uint32_t d = dst[i];
		if (!(d & kOpaque)) {
			// No partial alpha in the destination: round to opaque or nothing
			if (alpha >= 16) dst[i] = uint16_t(s);
			continue;
		}
		const uint32_t ss = (s | (s << 16)) & mask;
		d = (d | (d << 16)) & mask;
		d = ((ss * alpha + d * (32 - alpha)) >> 5) & mask;
		dst[i] = uint16_t(d | (d >> 16) | kOpaque);
	}
}

HOT void Expand(uint16_t* dst, const uint8_t* src, const uint16_t* pal, int n) {
	for (int i = 0; i < n; ++i) dst[i] = pal[src[i]];
}

}
