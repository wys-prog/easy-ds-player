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
#include <stdio.h>
#include <malloc.h>

struct Args { int argc; char** argv; };

int player_main(int, char**) ITCM_CODE;

static int playerThread(void* p) {
  auto* a = static_cast<Args*>(p);
  return player_main(a->argc, a->argv);
}

int main(int argc, char* argv[]) {
  static Thread thread;
  alignas(8) static uint8_t stack[64 * 1024];
  static Args args;
  args = {argc, argv};

  threadPrepare(&thread, playerThread, &args, stack + sizeof(stack), MAIN_THREAD_PRIO);
  threadAttachLocalStorage(&thread, memalign(8, threadGetLocalStorageSize()));
  threadStart(&thread);
  return threadJoin(&thread);
}
