#include <nds.h>
#include <cstdio>

#include "heap.hpp"

#include "player.h"
#include "async_handler.h"
#include "audio.h"
#include "cache.h"
#include "rand.h"
#include "cmdline_parser.h"
#include "game_dynrpg.h"
#include "filefinder.h"
#include "filefinder_rtp.h"
#include "fileext_guesser.h"
#include "filesystem_hook.h"
#include "game_actors.h"
#include "game_battle.h"
#include "game_destiny.h"
#include "game_map.h"
#include "game_enemyparty.h"
#include "game_ineluki.h"
#include "game_party.h"
#include "game_player.h"
#include "game_switches.h"
#include "game_screen.h"
#include "game_pictures.h"
#include "game_system.h"
#include "game_variables.h"
#include "game_strings.h"
#include "game_targets.h"
#include "game_windows.h"
#include "graphics.h"
#include "input.h"
#include <lcf/ldb/reader.h>
#include <lcf/lmt/reader.h>
#include <lcf/lsd/reader.h>
#include "main_data.h"
#include "output.h"
#include "player.h"
#include <lcf/reader_lcf.h>
#include <lcf/reader_util.h>
#include "scene_battle.h"
#include "scene_logo.h"
#include "scene_map.h"
#include "utils.h"
#include "game_quit.h"
#include "scene_settings.h"
#include "scene_title.h"
#include "instrumentation.h"
#include "transition.h"
#include "baseui.h"
#include "message_overlay.h"
#include "audio_midi.h"
#include "maniac_patch.h"

namespace nds {
  void _ndsMainLoop (void) ITCM_CODE;

  __attribute__((target("arm")))
  void _ndsMainLoop (void) {
    swiWaitForVBlank();

    // Affiche la memoire une fois par seconde (remplace le thread)
    static int frames = 0;
    if (++frames >= 60) {
      frames = 0;
      iprintf("used %luKB free %luKB\r", getUsedHeap() >> 10, getAvailableHeap() >> 10);
    }

    Instrumentation::FrameScope iframe;
    Player::UpdateInput();

    if (!DisplayUi->ProcessEvents()) {
      Scene::PopUntil(Scene::Null);
      Player::Exit();
      return;
    }

    Scene::old_instances.clear();
    Scene::instance->MainFunction();
    Graphics::GetMessageOverlay().Update();
    Input::UpdateSystem();

    Player::Draw();

    Scene::old_instances.clear();

    if (!Transition::instance().IsActive() && Scene::instance->type == Scene::Null) {
      Player::Exit();
      return;
    }

	/** @todo screenshots */
  }
}