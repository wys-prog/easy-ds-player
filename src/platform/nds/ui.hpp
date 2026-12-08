#pragma once

#include <nds.h>
#include <cstdio>
#include "baseui.h"

namespace NinDS {
  class NinUi: public BaseUi {
  private:

  public:
    void UpdateDisplay (void) override;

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