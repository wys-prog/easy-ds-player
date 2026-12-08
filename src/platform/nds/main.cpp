#include <nds.h>
#include <fat.h>

#include "sys.h"

int main (void) {
  consoleDemoInit();
  
  if (! fatInitDefault()) crash("cannot init libfat!");

  return 0;
}