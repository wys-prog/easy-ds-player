#include <nds.h>
#include <chrono>
#include <thread>
#include <exception>
#include <filesystem>

#include "heap.hpp"
#include "vram.hpp"
#include "player.h"

/**
 * @brief Ends the program. This avoids using rtti and exceptions.
 * Removal of exceptions can free up to 2.5MiB on NDS builds!
 */
extern "C" void crash (const char*) ITCM_CODE;

void nds_terminate_it (void);

bool init_nds_subsystem (void) ITCM_CODE;

int main (void) {
  if (! init_nds_subsystem()) {
    crash ("cannot init nds!");
  }

  std::thread mem{[](void) -> void {
    while (true) {
      iprintf("used %luKB free %luKB\r",nds::getUsedHeap() >> 10, nds::getAvailableHeap() >> 10);
      std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
  }};

  std::set_terminate(nds_terminate_it);
  Player::Init({});
  Player::Run();
  return Player::exit_code;
}

extern "C" void crash (const char* msg) {
  iprintf("error: %s (aborted)\npress A to exit.", msg);

  while (1) {
    scanKeys();

    if (keysDown() & KEY_A)  exit (1);
    swiWaitForVBlank();
  }
}

void nds_terminate_it (void) {
  nds::seeHeap();
  crash ("terminate() called!");
}