/**
 * wyswys
 *
 * easy-ds-player -- A free and open source project that targets supporting
 * EasyRPG-Player on Nintendo DS.
 *
 * You may not use this file without specifying that sources from wys-prog, and
 * may refer him. A minimal reference would be Github username (wys-prog), but
 * using his Github page is much more prefered (https://github.com/wys-prog).
 *
 * This file does not provide you any WARRANTY nor a least a take of
 * RESPONSABILITY, but shall you know what usage you are doing of it ; And if
 * not, you truly are culprit of your deeds!
 *
 * This file is depending on EasyRPG-Player (https://github.com/EasyRPG/Player),
 * and may not be used in a context that does not accords with Player's usage
 * policies.
 */

#include "ndsui.hpp"

#include <nds.h>
#include <iostream>

#include "bitmap.h"

namespace NinDS::GraphicSoftware {
  col16* framebuffer = (col16*)0x06800000;

  constexpr unsigned short WIDTH = 256;
  constexpr unsigned short HEIGHT = 192;
  constexpr auto SCREEN = WIDTH * HEIGHT;

  void init(void) {
    vramSetBankA(VRAM_A_LCD);
    REG_DISPCNT = MODE_FB0;
  }

  void clear(col16 col) {
    for (int i = 0; i < SCREEN; i++) {
      framebuffer[i] = col;
    }
  }

  void clear(Color col) { clear(toRGB15(col)); }

  void drawPixel(ndpos y, ndpos x, col16 color) {
    framebuffer[y * WIDTH + x] = color;
  }

  void drawImage(ndpos y, ndpos x, ndpos height, ndpos width, col16 *buff) {
    if (!buff)
      return;

    for (int py = 0; py <= height; py++) {
      for (int px = 0; px <= width; px++) {
        int screenX = x + px;
        int screenY = y + py;

        if (screenX < 0 || screenX >= WIDTH || screenY < 0 || screenY >= HEIGHT)
          continue;

        framebuffer[screenY * WIDTH + screenX] = buff[py * width + px];
      }
    }
  }

  void drawImage(ndpos y, ndpos x, ndpos height, ndpos width, Color *buff) {
    if (!buff)
      return;

    for (ndpos py = 0; py <= height; py++) {
      for (ndpos px = 0; px <= width; px++) {
        ndpos screenX = x + px;
        ndpos screenY = y + py;

        if (screenX < 0 || screenX >= WIDTH || screenY < 0 || screenY >= HEIGHT)
          continue;

        framebuffer[screenY * WIDTH + screenX] = toRGB15(buff[py * width + px]);
      }
    }
  }

  void drawImage(ndpos y, ndpos x, ndpos height, ndpos width, Color* buff, int pitch) {
    if (!buff) return;

    const int srcStride = pitch / sizeof(Color);

    for (int py = 0; py < height; py++) {
      const int screenY = y + py;

      if (screenY < 0 || screenY >= HEIGHT) continue;

      const Color* row = buff + py * srcStride;

      for (int px = 0; px < width; px++) {
        const int screenX = x + px;

        if (screenX < 0 || screenX >= WIDTH) continue;

        framebuffer[screenY * 256 + screenX] = toRGB15(row[px]);
      }
    }
  }


  void present(const Bitmap& screen, uint16_t* vram) {
    const int w = std::min(screen.width(), 256);
    const int h = std::min(screen.height(), 192);
    const auto* row = static_cast<const uint8_t*>(screen.pixels());

    for (int y = 0; y < h; ++y, row += screen.pitch()) {
      const auto* src = reinterpret_cast<const uint32_t*>(row);
      for (int x = 0; x < w; ++x) {
        const uint32_t p = src[x];
        vram[y * 256 + x] = ((p >> 3) & 0x1F)          // red
          | (((p >> 11) & 0x1F) << 5)                // green
          | (((p >> 19) & 0x1F) << 10)               // blue
          | 0x8000;                                  // visible
      }
    }
  }
} // namespace NinDS::GraphicSoftware