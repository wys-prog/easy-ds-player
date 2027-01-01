#include <nds.h>
#include <fat.h>
#include <stdio.h>

static void init_nds_graphics (void) {
  /**
   * VRAM Banks A, B, C and D each provide 128KB of VRAM.
   * 4*128 = 512, which isn't bad at all.
   */
  vramSetBankA(VRAM_A_LCD);
  vramSetBankB(VRAM_B_LCD);
  vramSetBankD(VRAM_D_LCD);
  vramSetBankE(VRAM_E_LCD);
  vramSetBankF(VRAM_F_LCD);
  vramSetBankG(VRAM_G_LCD);
  vramSetBankH(VRAM_H_LCD);
  vramSetBankI(VRAM_I_LCD);
  REG_DISPCNT = MODE_FB0;
}

bool init_nds_subsystem (void) {
  consoleDemoInit();

  if (! fatInitDefault()) return false;

  init_nds_graphics();

  return true;
}