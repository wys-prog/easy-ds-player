#include <filesystem>

#include "filesystem_native.h"
#include "player.h"
#include "game_system.h"
#include "scene_logo.h"
#include "output.h"
#include "cache.h"
#include "audio_secache.h"
#include "audio_midi.h"

namespace WHacks {
  bool LoadGame (const std::string& game) {
    auto fs = NativeFilesystem(std::filesystem::path(game).parent_path(), FilesystemView());
    auto type = FileFinder::GetProjectType(fs);
    FilesystemView fsview = (FilesystemView)fs;

    if (type > FileFinder::ProjectType::Supported) {
      Output::Warning("Unsupported game engine");
      return false;
    }

    if (type == FileFinder::ProjectType::Unknown && !FileFinder::OpenViewToEasyRpgFile(fsview)) {
      Output::Warning("Invalid game directory: {}", game);
      return false;
    }

    FileFinder::SetGameFilesystem(fs);
    Player::CreateGameObjects();

    auto logos = Scene_Logo::LoadLogos();

    if (!logos.empty()) {
      Scene::Push(std::make_shared<Scene_Logo>(std::move(logos), 1));
    } else {
      Scene::PushTitleScene();
    }

    return true;
  }
}