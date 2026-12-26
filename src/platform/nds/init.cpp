#include <nds.h>
#include <fat.h>
#include <stdio.h>

static void init_nds_graphics (void) {
  vramSetBankA(VRAM_A_LCD);
  REG_DISPCNT = MODE_FB0;
}

bool init_nds_subsystem (void) {
  consoleDemoInit();

  if (! fatInitDefault()) return false;

  init_nds_graphics();

  return true;
}