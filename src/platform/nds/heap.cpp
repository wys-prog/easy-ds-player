#include <nds.h>
#include <cstdio>

namespace nds {
  unsigned long getUsedHeap (void) {
    return (unsigned long)(getHeapEnd() - getHeapStart());
  }
  
  unsigned long getAvailableHeap (void) {
    return (unsigned long)(getHeapLimit() - getHeapEnd());
  }

  unsigned long getTotalHeap () {
    return (unsigned long)(getUsedHeap() + getAvailableHeap());
  }

  void seeHeap (void) {
    iprintf("Heap start:     %p\n", getHeapStart());
    iprintf("Heap end:       %p\n", getHeapEnd());
    iprintf("Heap limit:     %p\n", getHeapLimit());
    iprintf("Heap size:      %lu KB\n", getUsedHeap() + getAvailableHeap() >> 10);
    iprintf("Heap used:      %lu KB\n", getUsedHeap() >> 10);
    iprintf("Heap available: %lu KB\n", getAvailableHeap() >> 10);
  }
}