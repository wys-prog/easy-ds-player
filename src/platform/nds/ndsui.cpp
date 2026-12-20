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

#include "upgrade/colorcache.hpp"
#include <iostream>
#include <nds.h>

namespace NinDS::GraphicSoftware {
  col16 *framebuffer = (col16 *)0x00;

  constexpr unsigned short WIDTH = 256;
  constexpr unsigned short HEIGHT = 192;
  constexpr auto SCREEN = WIDTH * HEIGHT;

  void init(void) {
    videoSetMode(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    int bg = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    framebuffer = (u16 *)bgGetGfxPtr(bg);
    clear(Color(0xFF, 0, 0, 0xFF));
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

    for (int py = 0; py < height; py++) {
      for (int px = 0; px < width; px++) {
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

    for (int py = 0; py < height; py++) {
      for (int px = 0; px < width; px++) {
        int screenX = x + px;
        int screenY = y + py;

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
} // namespace NinDS::GraphicSoftware