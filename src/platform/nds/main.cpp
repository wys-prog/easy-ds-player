#include <nds.h>
#include <fat.h>

#include "sys.h"

#include "player.h"

int main () {
  consoleDemoInit();
  
  if (! fatInitDefault()) crash("cannot init libfat!");

  Player::Init({});
  Player::Run();

  return Player::exit_code;
}