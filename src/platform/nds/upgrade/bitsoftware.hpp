#pragma once

#include <vector>
#include "color.h"
#include "rect.h"

namespace NinDS::Software {
  inline void FillRect (std::vector<Color>& buff, int width, Rect dst, Color col) {
    for (int py = dst.y; py < dst.y + dst.height; ++py) {
      for (int px = dst.x; px < dst.x + dst.width; ++px) {
        buff[py * width + px] = col;
      }
    }
  }
}