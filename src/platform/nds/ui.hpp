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
    bool ProcessEvents (void) override {
      scanKeys();
      const u32 held = keysHeld();

      keys[Input::Keys::JOY_DPAD_UP]        = held & KEY_UP;
      keys[Input::Keys::JOY_DPAD_DOWN]      = held & KEY_DOWN;
      keys[Input::Keys::JOY_DPAD_LEFT]      = held & KEY_LEFT;
      keys[Input::Keys::JOY_DPAD_RIGHT]     = held & KEY_RIGHT;
      keys[Input::Keys::JOY_A]              = held & KEY_A;
      keys[Input::Keys::JOY_B]              = held & KEY_B;
      keys[Input::Keys::JOY_X]              = held & KEY_X;
      keys[Input::Keys::JOY_Y]              = held & KEY_Y;
      keys[Input::Keys::JOY_SHOULDER_LEFT]  = held & KEY_L;
      keys[Input::Keys::JOY_SHOULDER_RIGHT] = held & KEY_R;
      keys[Input::Keys::JOY_START]          = held & KEY_START;
      keys[Input::Keys::JOY_BACK]           = held & KEY_SELECT;

      return true;
    }

    ITCM_CODE void UpdateDisplay (void) override {
      volatile u16* vram = (volatile u16*)VramBanks::A;
      const u8* pixels = (const u8*)this->main_surface->pixels();
      const int pitch = this->main_surface->pitch();

      for (int y = 0; y < 192; ++y) {
        const u32* top = (const u32*) (pixels + (y + y / 4) * pitch);
        const u32* bottom = (const u32*) ((const u8*)top + pitch);
        const int k = y & 3;

        auto column = [&](int x) {
          if (k == 0) return Mostly(top[x], bottom[x]);
          if (k == 3) return Mostly(bottom[x], top[x]);
          return Half(top[x], bottom[x]);
        };

        for (int x = 0; x < 320; x += 5) {
          const u32 a = column(x), b = column(x + 1), c = column(x + 2),
          d = column(x + 3), e = column(x + 4);

          *vram++ = To15(Mostly(a, b));
          *vram++ = To15(Half(b, c));
          *vram++ = To15(Half(c, d));
          *vram++ = To15(Mostly(e, d));
        }
      }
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

    NdsUi (long int &, long int &, const Game_Config &cfg): BaseUi(cfg) {
      const DynamicFormat format(32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000, PF::NoAlpha);
      Bitmap::SetFormat(Bitmap::ChooseFormat(format));
      this->main_surface = Bitmap::Create(320, 240, false);
      this->back_color = Color(0xFE, 0xE, 0xA, 255);
    }

  private:
    /** So this is something like 50% a and 50% b */
    __attribute__((target("arm"))) static constexpr u32 Half (u32 a, u32 b) {
      return (a & b) + (((a ^ b ) & 0xFEFEFEFE) >> 1);
    }

    /** This is 75% a and 25% b */
    __attribute__((target("arm"))) static constexpr u32 Mostly (u32 a, u32 b) {
      return Half(a, Half(a, b));
    }

    __attribute__((target("arm"))) static constexpr u16 To15 (u32 c) {
      return ((c >> 3) & 0x001F) | ((c >> 6) & 0x03E0) | ((c >> 9) & 0x7C00) | BIT(15);
    }
  };
}

#define PLAYER_UI nds::NdsUi