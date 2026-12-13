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

#include <stdio.h>

#include "sys.h"

MK_NORETURN void crash (const char*) ITCM_CODE;

void crash (const char* pms) {
  printf("error: %s", pms);

  while (1) {
    swiWaitForVBlank();
    scanKeys();
    if (keysDown() & KEY_B) exit(1);
  }
}