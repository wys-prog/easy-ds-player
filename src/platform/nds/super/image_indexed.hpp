#pragma once

#include <cstdint>
#include <istream>

/** A 256 color image, 1 byte per pixel. pixels and palette are owned by the caller (free) */
struct IndexedImage {
	int width = 0, height = 0, pitch = 0;
	uint8_t* pixels = nullptr;
	uint16_t* palette = nullptr; // 256 entries, 15 bit + opaque bit 15
};

/**
 * Loads a paletted PNG or XYZ without any 32 bit buffer.
 * Returns false for every other image; the stream is rewound in both cases.
 */
bool ReadIndexed(std::istream& is, bool transparent, IndexedImage& out);
