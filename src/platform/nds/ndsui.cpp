#include "ndsui.hpp"

#include <nds.h>

namespace NinDS::GraphicSoftware {
  col16* framebuffer = (col16*)0x06800000;

  constexpr unsigned short WIDTH  = 256;
  constexpr unsigned short HEIGHT = 192;
  constexpr auto SCREEN = WIDTH * HEIGHT;

  void init (void) {
    REG_DISPCNT = MODE_FB0;
    vramSetBankA(VRAM_A_LCD);

    clear(Color(0, 0xFF, 0xB, 0));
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