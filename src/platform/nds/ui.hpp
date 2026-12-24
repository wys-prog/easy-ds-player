#pragma once

#include "baseui.h"

namespace nds {
  class NdsUi: public BaseUi {
  public:
    bool ProcessEvents (void) override {}
    void UpdateDisplay (void) override {}
    void vGetConfig (Game_ConfigVideo&) const override {}

    NdsUi (long int&, long int&, const Game_Config &cfg): BaseUi(cfg) {}
  };
}

#define PLAYER_UI nds::NdsUi