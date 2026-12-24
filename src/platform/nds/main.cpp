#include <nds.h>
#include <fat.h>

#include "player.h"

extern "C" void crash (const char*);

bool init_nds_subsystem (void);

int main (void) {
  if (! init_nds_subsystem()) {
    crash ("cannot init libfat!");
  }

  Player::Init({});
  Player::Run();

  return Player::exit_code;
}