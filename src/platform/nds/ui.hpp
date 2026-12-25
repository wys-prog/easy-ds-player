#pragma once

#include <nds.h>
#include "baseui.h"
#include "super/bitmap.hpp"
#include "ndsbm.hpp"

namespace nds {
  
  enum class VramBanks: unsigned {
    A = 0x06800000,
    B = 0x06820000,
    C = 0x06840000,
    D = 0x06860000,
  };
  
  class NdsUi: public BaseUi {
  public:
    inline static constexpr unsigned nds_screen_pixels = 256*192;
    
    bool ProcessEvents (void) override {

      return true;
    }

    void UpdateDisplay (void) override {
      u16* vram = (u16*)VramBanks::A;
      this->DrawBitmap(vram, *(this->main_surface), 0, 0);
    }

    void vGetConfig (Game_ConfigVideo &cfg) const override {
      cfg.fps_limit.Set(60);
      cfg.fps_limit.SetLocked(true);
      cfg.fullscreen.SetLocked(true);
      cfg.window_height.Set(192);
      cfg.window_width.Set(256);
      cfg.window_height.SetLocked(true);
      cfg.window_width.SetLocked(true);
    }

    NdsUi (long int &x, long int &y, const Game_Config &cfg): BaseUi(cfg) {
      this->main_surface = Bitmap::Create(x, y);
    }

  private:

    void DrawBitmap(u16* vram, const Bitmap& bitmap, int x, int y) {
      for (int py = 0; py < bitmap.height(); ++py) {
        for (int px = 0; px < bitmap.width(); ++px) {
          int dx = x + px;
          int dy = y + py;

          if (dx < 0 || dx >= 256 || dy < 0 || dy >= 192) continue;

          Color c = bitmap.GetColorAt(px, py);

          if (c.alpha == 0) continue;

          vram[dy * 256 + dx] = RGB15(c.red >> 3, c.green >> 3, c.blue >> 3) | BIT(15);
        }
      }
    }

    void DrawNDSBitmap(u16* vram, const NDSBitmap& bmp, int x, int y) {
      for (int py = 0; py < bmp.height; py++) {
        int dy = y + py;

        if (dy < 0 || dy >= 192) continue;

        for (int px = 0; px < bmp.width; px++) {
          int dx = x + px;

          if (dx < 0 || dx >= 256) continue;

          u16 color = bmp.pixels[py * bmp.width + px];

          if (!(color & BIT(15))) continue;

          vram[dy * 256 + dx] = color;
        }
      }
    }
  };
}

#define PLAYER_UI nds::NdsUi