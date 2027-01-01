#include "vram.hpp"
#include <cstddef>
#include <cstdint>

namespace nds {
  struct {
    bool banks[6] = {};
  } VramBankStates;

  constexpr unsigned BankCount = 6;

  constexpr unsigned sizes[BankCount] = {
    128 * 1024, 64 * 1024, 16 * 1024,
    16 * 1024,  32 * 1024, 16 * 1024
  };

  constexpr uintptr_t addresses[BankCount] = {
    0x06860000, 0x06880000, 0x06890000,
    0x06894000, 0x06898000, 0x068A0000
  };

  void* takeVramBank (void* p) {
    const uintptr_t addr = reinterpret_cast<uintptr_t>(p);

    for (unsigned i = 0; i < BankCount; ++i) {
      if (addr == addresses[i]) {
        if (! VramBankStates.banks[i]) {
          VramBankStates.banks[i] = true;
          return p;
        }
      }
    }

    return nullptr;
  }

  bool isVramBankBusy (void* p) {
    const uintptr_t addr = reinterpret_cast<uintptr_t>(p);

    for (unsigned i = 0; i < BankCount; ++i) {
      if (addr == addresses[i])
        return VramBankStates.banks[i];
    }

    /** Reserved banks and unknown addresses. */
    return false;
  }

  void* getVramBank (unsigned len) {
    for (unsigned i = BankCount; i > 0; --i) {
      if (!VramBankStates.banks[i] && sizes[i] >= len) {
        VramBankStates.banks[i] = true;
        return reinterpret_cast<void *>(addresses[i]);
      }
    }

    return nullptr;
  }

  void freeVramBank (void* p) {
    const uintptr_t addr = reinterpret_cast<uintptr_t>(p);

    for (unsigned i = 0; i < BankCount; ++i) {
      if (addr == addresses[i]) {
        VramBankStates.banks[i] = false;
        return;
      }
    }
  }

  bool copyToVram16 (void* dst, const void* src, unsigned length) {
    if (!dst || !src || (length & 1)) return false;

    if ((reinterpret_cast<uintptr_t>(dst) & 1) || (reinterpret_cast<uintptr_t>(src) & 1)) return false;

    auto* d = static_cast<volatile uint16_t*>(dst);
    auto* s = static_cast<const uint16_t*>(src);

    for (unsigned i = 0; i < length / 2; ++i) d[i] = s[i];

    return true;
  }


  unsigned getTotalVram() {
    unsigned total = 0;

    for (unsigned i = 0; i < BankCount; ++i) total += sizes[i];

    return total;
  }

  unsigned getReservedVram() {
    return 3 * 128 * 1024;
  }

  unsigned getTotalUserVram() {
    return getTotalVram() - getReservedVram();
  }

  unsigned getUsedUserVram() {
    unsigned used = 0;

    for (unsigned i = 0; i < BankCount; ++i) {
     if (VramBankStates.banks[i]) used += sizes[i];
    }

    return used;
  }

  unsigned getFreeVram() {
    return getTotalVram() - getReservedVram() - getUsedUserVram();
  }
} // namespace nds