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

#include <nds.h>
#include <fat.h>
#include <cstdlib>

#include "sys.h"

#include "player.h"
#include "ui.hpp"

#include "ndsui.hpp"
#include "upgrade/colorcache.hpp"

#pragma message("Building an NDS main!")

Color randomColor() {
  return Color(
    rand() % 256,
    rand() % 256,
    rand() % 256,
    255
  );
}

int main (void) {
  consoleDemoInit();
  srand(time(NULL));

  if (! fatInitDefault()) crash("cannot init libfat!");
  
  iprintf("easy-ds-player...\n");

  Player::Init({"--project-path", "/Users/wys/Games/Yume Nikki/"});
  Player::Run();

  return Player::exit_code;
}