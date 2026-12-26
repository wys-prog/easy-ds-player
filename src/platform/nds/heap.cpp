#include <nds.h>
#include <cstdio>

namespace nds {
  void seeHeap (void) {
    iprintf("Heap start: %p\n", getHeapStart());
    iprintf("Heap end:   %p\n", getHeapEnd());
    iprintf("Heap limit: %p\n", getHeapLimit());

    iprintf("Heap size:  %lu KB\n", (unsigned long)(getHeapLimit() - getHeapStart()) / 1024);
  }

  unsigned long getUsedHeap (void) {
    return (unsigned long)(getHeapLimit() - getHeapStart());
  }
}