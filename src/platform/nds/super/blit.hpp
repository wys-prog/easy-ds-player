// Low level 15-bit row kernels for the Nintendo DS. GPLv3, part of EasyRPG Player port.
#pragma once
#include <cstdint>

/**
 * Pixel = DS native ABGR1555: bit 15 opaque, bits 10-14 blue, 5-9 green, 0-4 red.
 * Every write is 16 or 32 bit, so all destinations may be in VRAM
 * (the DS silently drops 8 bit writes to VRAM).
 */
#ifdef __NDS__
// Declared here so that callers know the kernels are out of branch range (ITCM)
#define EP_ITCM_CALL __attribute__((long_call))
#else
#define EP_ITCM_CALL
#endif

namespace Blit {

constexpr uint16_t kOpaque = 0x8000;
constexpr int kAlphaMax = 32;

inline uint16_t Pack(int r, int g, int b) {
	return uint16_t(kOpaque | (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10));
}

EP_ITCM_CALL void Copy(uint16_t* dst, const uint16_t* src, int n);
EP_ITCM_CALL void Fill(uint16_t* dst, uint16_t color, int n);
/** Copies only opaque pixels */
EP_ITCM_CALL void Keyed(uint16_t* dst, const uint16_t* src, int n);
/** Blends opaque source pixels, alpha in 1..31 */
EP_ITCM_CALL void Alpha(uint16_t* dst, const uint16_t* src, int n, int alpha);
/** Expands palette indices */
EP_ITCM_CALL void Expand(uint16_t* dst, const uint8_t* src, const uint16_t* pal, int n);

}
