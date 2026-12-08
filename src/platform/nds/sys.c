#include <stdio.h>

#include "sys.h"

void crash (const char* pms) {
  printf("error: %s", pms);

  while (1) {
    swiWaitForVBlank();
    scanKeys();
    if (keysDown() & KEY_B) exit(1);
  }
}