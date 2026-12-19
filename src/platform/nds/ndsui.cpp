/**
 * wyswys
 * 
 * easy-ds-player -- A free and open source project that targets supporting EasyRPG-Player on Nintendo DS.
 * 
 * You may not use this file without specifying that sources from wys-prog, and may refer him.
 * A minimal reference would be Github username (wys-prog), but using his Github page is much more
 * prefered (https://github.com/wys-prog).
 * 
 * This file does not provide you any WARRANTY nor a least a take of RESPONSABILITY, but shall you know what
 * usage you are doing of it ; And if not, you truly are culprit of your deeds!
 * 
 * This file is depending on EasyRPG-Player (https://github.com/EasyRPG/Player), and may not be used in a context
 * that does not accords with Player's usage policies.
 */

#include "ndsui.hpp"

#include <nds.h>
#include "upgrade/colorcache.hpp"

namespace NinDS::GraphicSoftware {
  col16* framebuffer = (col16*)0x06800000;

  constexpr unsigned short WIDTH  = 256;
  constexpr unsigned short HEIGHT = 192;
  constexpr auto SCREEN = WIDTH * HEIGHT;

  void init (void) {
    REG_DISPCNT = MODE_FB0;
    vramSetBankA(VRAM_A_LCD);
    auto pixels = NCoco::load("fat:/data/easyrpg-player/logo.ncco").pixels.data();
    if (! pixels) {
      clear(Color(0xE&0x1F, 0, 0xA&0x1F, 0xFF&0x1F));
    }

    drawImage(0, 0, 192, 256, pixels);
  }

  void clear (col16 col) {
    for (int i = 0; i < SCREEN; i++) {
      framebuffer[i] = col;
    }
  }

  void clear (Color col) {
    clear(toRGB15(col));
  }

  void drawPixel (ndpos y, ndpos x, col16 color) {
    framebuffer[y * WIDTH + x] = color;
  }

  void drawImage (ndpos y, ndpos x, ndpos height, ndpos width, col16* buff) {
    if (buff) {
      for (ndpos py = y; py <= height; py++) {
        for (ndpos px = x; px <= width; px++) {
          framebuffer[(y + py) * WIDTH + (x + px)] = buff[py * width + px];
        }
      }
    }
  }

  void drawImage (ndpos y, ndpos x, ndpos height, ndpos width, Color* buff) {
    if (buff) {
      for (ndpos py = y; py <= height; py++) {
        for (ndpos px = x; px <= width; px++) {
          framebuffer[(y + py) * WIDTH + (x + px)] = toRGB15(buff[py * width + px]);
        }
      }
    }
  }
}