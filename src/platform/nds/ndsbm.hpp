#pragma once

#include <nds.h>
#include <cstdio>
#include <cstdlib>

#include "pixel_format.h"

struct NDSBitmap {
  u16 width;
  u16 height;
  u16* pixels;
  bool owns{true};

  ~NDSBitmap (void) {
    if (pixels && owns) free(pixels);
  }

  inline static DynamicFormat format = DynamicFormat(16, 0x001F, 0x03E0, 0x7C00, 0x0000, PF::AlphaType::NoAlpha);
};

bool LoadNDSBitmap(const char *path, NDSBitmap &bmp);
