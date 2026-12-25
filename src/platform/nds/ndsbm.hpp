#pragma once

#include <nds.h>
#include <cstdio>
#include <cstdlib>

struct NDSBitmap {
  u16 width;
  u16 height;
  u16* pixels;

  ~NDSBitmap (void) {
    if (pixels) free(pixels);
  }
};