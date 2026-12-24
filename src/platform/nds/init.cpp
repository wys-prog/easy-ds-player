#include <nds.h>
#include <fat.h>

bool init_nds_subsystem (void) {
  consoleDemoInit();

  if (! fatInitDefault()) return false;

  // Graphics

  return true;
}