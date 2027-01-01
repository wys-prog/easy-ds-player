#include "vram.hpp"

namespace nds {
  struct {
    /*VRAM Bank A is ALWAYS used by the presenter! */
    bool banks[6];
  } VramBankStates;

  bool isVramBankBusy (void* p) {
    switch ((unsigned)p) {
      case 0x06800000: return false; // Presenter (reserved!)
      case 0x06820000: return false; // NdsUi->main_surfece (reserved!)
      case 0x06840000: return false; // Console (reserved!)
      case 0x06860000: return VramBankStates.banks[0];
      case 0x06880000: return VramBankStates.banks[1];
      case 0x06890000: return VramBankStates.banks[2];
      case 0x06894000: return VramBankStates.banks[3];
      case 0x06898000: return VramBankStates.banks[4];
      case 0x068A0000: return VramBankStates.banks[5];
      default: return false;
    }
  }

  void* getVramBank(unsigned len) {
    constexpr unsigned sizes[] = {
      128 * 1024,
      64 * 1024,  16 * 1024,  16 * 1024,
      32 * 1024,  16 * 1024
    };

    constexpr unsigned addresses[] = {
      0x06860000,
      0x06880000, 0x06890000, 0x06894000,
      0x06898000, 0x068A0000
    };

    for (unsigned i = 0; i < 8; ++i) {
      if (!VramBankStates.banks[i] && sizes[i] >= len) {
        VramBankStates.banks[i] = true;
        return reinterpret_cast<void*>(addresses[i]);
      }
    }

    return nullptr;
  }
  
  void freeVramBank(void* p) {
    constexpr unsigned addresses[] = {
      0x06860000,
      0x06880000, 0x06890000, 0x06894000,
      0x06898000, 0x068A0000
    };
    
    for (unsigned i = 0; i < 7; ++i) {
      if (reinterpret_cast<unsigned>(p) == addresses[i]) {
        VramBankStates.banks[i] = false;
        return;
      }
    }
  }
}