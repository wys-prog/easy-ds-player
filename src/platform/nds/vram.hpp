#pragma once

namespace nds {
  enum class VramBanks: unsigned {
    A = 0x06800000, // 128 KB (presenting)
    B = 0x06820000, // 128 KB
    C = 0x06840000, // 128 KB (console demo)
    D = 0x06860000, // 128 KB
    E = 0x06880000, //  64 KB
    F = 0x06890000, //  16 KB
    G = 0x06894000, //  16 KB
    H = 0x06898000, //  32 KB
    I = 0x068A0000, //  16 KB
  };

  bool isVramBankBusy (void*);
  void* getVramBank (unsigned); // Anyways, we can't ask for more than 128KiB
  void freeVramBank (void*);
  bool copyToVram16 (void*, const void*, unsigned);
  void* takeVramBank (void*);

  unsigned getTotalVram (void);
  unsigned getReservedVram (void);
  unsigned getFreeVram (void);
  unsigned getTotalUserVram (void);
  unsigned getUsedUserVram (void);
}