#include <nds.h>
#include <fat.h>
#include <atomic>
#include <chrono>
#include <thread>
#include <filesystem>

#include "heap.hpp"
#include "player.h"

/**
 * @brief Ends the program. This avoids using rtti and exceptions.
 * Removal of exceptions can free up to 2.5MiB on NDS builds!
 */
extern "C" void crash (const char*) ITCM_CODE;

void nds_terminate_it (void);

bool init_nds_subsystem (void) ITCM_CODE;

void pthrun (void) {
  while (1) {
    iprintf("memory : %luKB (%luKB)/%luKB\r", 
      nds::getUsedHeap() >> 10, 
      nds::getAvailableHeap() >> 10, 
      nds::getTotalHeap() >> 10);
    std::this_thread::sleep_for(std::chrono::microseconds(100));
  }
}

int main (void) {
  if (! init_nds_subsystem()) {
    crash ("cannot init nds!");
  }
  
  std::thread thmem{pthrun};
  std::set_terminate(nds_terminate_it);
  Player::Init({});
  Player::Run();

  thmem.join();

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