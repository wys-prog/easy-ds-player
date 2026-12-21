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

#pragma once

#include <nds.h>
#include <cstdio>

#include "baseui.h"
#include "bitmap.h"
#include "ndsui.hpp"
#include "keys.h"

namespace NinDS {
  class NinUi: public BaseUi {
  private:
  
  public:
    NinUi(long int& x, long int& y, const Game_Config &cfg): BaseUi(cfg) {
      GraphicSoftware::init();
      main_surface = Bitmap::Create(x, y, false);
      this->back_color = Color(0x23, 0xE, 0xDE, 0xFF);
    }
    
    void UpdateDisplay (void) override {
      Color* pixels = static_cast<Color*>(main_surface->pixels());
      
      GraphicSoftware::drawImage(0, 0,
        main_surface->height(),
        main_surface->width(),
        pixels,
        main_surface->pitch()
      );

      swiWaitForVBlank();
    }


    bool ProcessEvents (void) override {
      scanKeys();
      u32 down = keysDown();

      this->keys[Input::UP] = down & KEY_UP;
      this->keys[Input::DOWN] = down & KEY_DOWN;
      this->keys[Input::LEFT] = down & KEY_LEFT;
      this->keys[Input::RIGHT] = down & KEY_RIGHT;
      this->keys[Input::DECISION] = down & KEY_A;
      this->keys[Input::CANCEL] = down & KEY_B;

      return true;
    }

    bool HandleErrorOutput(const std::string& msg) override {
      printf("err: %s", msg.c_str());
      return true;
    }

    Rect GetWindowMetrics() const override {
      return Rect{0, 0, 256, 192};
    }

    void vGetConfig(Game_ConfigVideo&) const override {
      return;
    }
  };
}

#define PLAYER_UI NinDS::NinUi