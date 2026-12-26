#include <nds.h>
#include <fat.h>
#include <filesystem>

#include "player.h"

/**
 * @brief Ends the program. This avoids using rtti and exceptions.
 * Removal of exceptions can free up to 2.5MiB on NDS builds!
 */
extern "C" void crash (const char*) ITCM_CODE;

bool init_nds_subsystem (void) ITCM_CODE;

int main (void) {
  if (! init_nds_subsystem()) {
    crash ("cannot init libfat!");
  }
  
  iprintf("pwd: %s\n", std::filesystem::current_path().c_str());

  Player::Init({});
  Player::Run();
  
  return Player::exit_code;
}

extern "C" void crash (const char* msg) {
  iprintf("error: %s (aborted)\npress A to exit.", msg);

  while (1) {
    scanKeys();

    if (keysDown() & KEY_A)  exit (1);
    swiWaitForVBlank();
  }
}