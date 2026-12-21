#pragma once

#include <string>
#include "scene.h"

namespace WHacks {
  bool LoadGame (const std::string&);

  class Scene_VBootGame: public Scene {
  public:
    Scene_VBootGame (const std::string& g): gamepath(g) {}
  
    void Start (void) override {
      iprintf("Starting game %s", gamepath.c_str());
      if (! LoadGame(gamepath)) {
        iprintf("failed to start hack-in game!\n");
        Push(std::make_shared<Scene_GameBrowser>());
      }
    }

    void vUpdate (void) override {

    }

  private:
    std::string gamepath;
  };
}