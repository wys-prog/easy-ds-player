#pragma once

#include <nds.h>
#include "baseui.h"
#include "super/bitmap.hpp"
#include "ndsbm.hpp"
#include "output.h"

extern "C" {
  void crash (const char*);
}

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

    ITCM_CODE __attribute__((target("arm"))) void UpdateDisplay (void) override {
      u32* out = (u32*)VramBanks::A;
      const u8* pixels = (const u8*)this->main_surface->pixels();
      const int pitch = this->main_surface->pitch(); // 640 bytes

      u32 line[160]; // one vertically filtered row, 2 pixels per word

      for (int y = 0; y < 192; ++y) {
        const u32* top = (const u32*)(pixels + (y + y / 4) * pitch);
        const u32* bottom = (const u32*)((const u8*)top + pitch);

        switch (y & 3) {
          case 0:
            for (int i = 0; i < 160; ++i) line[i] = Mostly(top[i], bottom[i]);
            break;
          case 3:
            for (int i = 0; i < 160; ++i) line[i] = Mostly(bottom[i], top[i]);
            break;
          default:
            for (int i = 0; i < 160; ++i) line[i] = Half(top[i], bottom[i]);
        }

        // 5 source pixels -> 4 screen pixels
        const u16* in = (const u16*)line;
        for (int x = 0; x < 256; x += 4, in += 5) {
          const u32 a = in[0], b = in[1], c = in[2], d = in[3], e = in[4];

          *out++ = Mostly(a, b) | (Half(b, c) << 16);
          *out++ = Half(c, d) | (Mostly(e, d) << 16);
        }
      }
    }

    void vGetConfig (Game_ConfigVideo &cfg) const override {
      cfg.fps_limit.Set(60);
      cfg.fps_limit.SetLocked(true);
    }

    NdsUi (long int &, long int &, const Game_Config &cfg): BaseUi(cfg) {
      const DynamicFormat format(32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000, PF::NoAlpha);
      Bitmap::SetFormat(Bitmap::ChooseFormat(format));
      // Ecran interne en VRAM, juste apres l'image affichee
      this->main_surface = Bitmap::Create((void*)0x06818000, 320, 240, 640, NDSBitmap::format);
      this->main_surface->Clear();
      this->back_color = Color(0xFE, 0xE, 0xA, 255);
    }

    bool vChangeDisplaySurfaceResolution (int, int) override {
      Output::Warning("Player does not change resolution on NDS");
      return false;
    }

    bool HandleErrorOutput(const std::string& msg) { 
      crash (msg.c_str());
      return true; 
    }

  private:
    /** 50% a, 50% b. Works on one or two 15 bit pixels at once */
    __attribute__((target("arm"), always_inline)) static inline u32 Half (u32 a, u32 b) {
      return (a & b) + (((a ^ b) & 0x7BDE7BDE) >> 1);
    }

    /** 75% a, 25% b */
    __attribute__((target("arm"), always_inline)) static inline u32 Mostly (u32 a, u32 b) {
      return Half(a, Half(a, b));
    }

    __attribute__((target("arm"))) static constexpr u16 To15 (u32 c) {
      return ((c >> 3) & 0x001F) | ((c >> 6) & 0x03E0) | ((c >> 9) & 0x7C00) | BIT(15);
    }
  };
}

#define PLAYER_UI nds::NdsUi