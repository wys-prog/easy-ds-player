#include <nds.h>
#include <cstdio>
#include <malloc.h>

namespace nds {
  unsigned long getUsedHeap (void) {
    // Octets reellement alloues (baisse apres un free)
    return (unsigned long)mallinfo().uordblks;
  }
  
  unsigned long getAvailableHeap (void) {
    // Jamais utilise + blocs liberes reutilisables
    return (unsigned long)(getHeapLimit() - getHeapEnd()) + mallinfo().fordblks;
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